// Domain: web-frontend
#include "ui/goals/roadmap_view.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/api.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::goal_screen {

using portus::Json;

namespace {

constexpr std::size_t kMonthLength = 7;		//2026-03

bool is_hex_color(std::string_view text) {
	const auto is_hex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); };
	return (text.size() == 4 || text.size() == 7) && text.starts_with('#') && std::ranges::all_of(text.substr(1), is_hex);
}

//ファイルに書かれた色の印。style 属性には値を入れられないので、小さな SVG にする
Html color_mark(const Json& color) {
	const std::string& text = color.as_string();
	return html(R"(<svg class="color-mark" viewbox="0 0 4 4" aria-hidden="true"><rect width="4" height="4" fill="{}"></rect></svg>)", is_hex_color(text) ? text : "gray");
}

//0〜100 の数のときだけ
std::string percent(const Json& value, std::string_view before = "") {
	const bool is_shown = value.is_number() && value.as_number() >= 0 && value.as_number() <= 100;
	return is_shown ? std::string(before) + plain(value) + "%" : "";
}

std::string stars(const Json& importance) {
	constexpr int kMost = 3;
	const int count = std::clamp(static_cast<int>(importance.as_number()), 0, kMost);
	std::string out;
	for (int at = 0; at < kMost; ++at) out += at < count ? "★" : "☆";
	return out;
}

Html achievement_badge(const Json& month) {
	if (month.is_null()) return {};
	const Json& value = month.at("achievement");
	if (!value.is_number()) return badge("月末評価待ち");
	constexpr double kGood = 80;
	constexpr double kHalf = 50;
	return badge("達成率 " + plain(value) + "%", value.as_number() >= kGood ? "good" : value.as_number() >= kHalf ? "busy" : "bad");
}

Html contract_badge(const Json& contract) {
	if (contract.is_null()) return {};
	const std::string grade = plain(contract.at("grade"));
	return html(R"(<span class="badge {}" title="違反 {} 件・{}">連結 {}</span>)", grade == "A" ? "good" : grade == "B" ? "plain" : grade == "C" ? "busy" : "bad",
		plain(contract.at("summary").at("violations")), plain(contract.at("generated")), grade);
}

Html month_goals(const Json& month) {
	if (month.at("goals").items().empty()) return html(R"(<p class="muted">この月の目標は未設定です</p>)");
	Html items;
	for (const Json& goal : month.at("goals").items()) {
		const Json& done = goal.at("done");
		const std::string_view mark = done == Json(true) ? "✅" : done == Json(false) ? "✖" : "⬜";
		const std::string metric = plain(goal.at("metric"));
		items += html(R"(<li class="{}"><span>{}</span><span>{}</span>{}</li>)", done == Json(false) ? "missed" : "", mark, plain(goal.at("text")), metric.empty() ? Html() : html(R"(<span class="muted">{}</span>)", metric));
	}
	return html(R"(<ul class="goal-list">{}</ul>)", items);
}

Html member_row(const Json& member) {
	const std::string label = plain(member.at("statusLabel"));
	return html(R"(<tr title="{}"><td>{}</td><td class="stars">{}</td><td class="md-right">{}</td><td class="md-right">{}</td><td>{}</td></tr>)", plain(member.at("role")), plain(member.at("repo")), stars(member.at("importance")),
		percent(member.at("completion")), percent(member.at("mediumTermTarget"), "中期 "), label.empty() ? plain(member.at("status")) : label);
}

Html line_view(const Json& line, const std::string& month) {
	const Json& about = line.at("line");
	const Json& current = line.at("currentMonth");
	const double total = line.at("goalTotal").as_number();
	Html members;
	for (const Json& member : line.at("members").items()) members += member_row(member);
	const std::string maturity = plain(line.at("refMaturity"));
	return html(R"(<article class="panel line"><div class="toolbar">{}<h3>{} {}</h3>{}<span class="muted">{}</span><span class="grow"></span><span class="muted" title="構成リポの重み付き平均成熟度。主観の参考値">参考成熟度 {}</span>{}</div>
<div class="toolbar"><strong>{}</strong><span>{}</span>{}<progress max="{}" value="{}"></progress><span class="muted">目標 {}/{}</span></div>{}
<details><summary>構成リポ {} (うち中核 {}) と現状</summary><p>{}</p><div class="table-box"><table class="members">{}</table></div></details></article>)",
		color_mark(about.at("accent")), plain(about.at("icon")), plain(about.at("title")), badge(plain(about.at("visibility"))), plain(about.at("subtitle")), maturity.empty() ? std::string(kNothing) : maturity + "%", contract_badge(line.at("contract")),
		current.is_null() ? month : plain(current.at("month")), current.is_null() ? "計画未作成" : plain(current.at("theme")), achievement_badge(current), plain(Json(std::max(1.0, total))), plain(line.at("goalDone")), plain(line.at("goalDone")), plain(line.at("goalTotal")), month_goals(current),
		plain(line.at("memberCount")), plain(line.at("coreCount")), plain(about.at("status")), members);
}

Html month_picker(const Json& found) {
	const std::string& shown = found.at("month").as_string();
	std::vector<std::string> months;
	for (const Json& month : found.at("availableMonths").items()) months.push_back(month.as_string());
	if (std::ranges::find(months, shown) == months.end()) months.insert(months.begin(), shown);
	Html options;
	for (const std::string& month : months) options += html(R"(<option value="{}" {}>{}</option>)", month, selected(month == shown), month_label(month));
	return html(R"(<form class="inline" method="get" action="{}" data-auto data-part="goals"><select name="month" aria-label="表示する月">{}</select></form>)", Link(kPath), options);
}

std::string failed_repos(const Json& errors) {
	std::string out;
	for (const Json& error : errors.items()) out += (out.empty() ? "" : ", ") + plain(error.at("repo"));
	return out;
}

Html lines_view(const Json& found) {
	const std::string& month = found.at("month").as_string();
	double done = 0;
	double total = 0;
	Html lines;
	for (const Json& line : found.at("lines").items()) {
		done += line.at("goalDone").as_number();
		total += line.at("goalTotal").as_number();
		lines += line_view(line, month);
	}
	if (lines.empty()) return empty_note("ロードマップ (roadmap-* リポ) がまだありません。");
	const std::string failed = failed_repos(found.at("errors"));
	return html(R"(<div class="toolbar">{}<span>{} 事業ライン ・ {}/{} 達成</span><span class="muted">更新 {}</span></div>{}{})", month_picker(found), plain(found.at("count")), grouped(done), grouped(total), plain(found.at("generated")),
		failed.empty() ? Html() : html(R"(<p class="failure">読めなかったもの: {}</p>)", failed), lines);
}

}

std::string month_label(const std::string& month) {
	if (month.size() != kMonthLength) return month;
	const std::string number = month[5] == '0' ? month.substr(6) : month.substr(5);
	return month.substr(0, 4) + "年" + number + "月";
}

Html public_goals_view(const Visit& visit) {
	Html body;
	try {
		const Json found = visit.get("/api/public-goals");
		for (const Json& goal : found.at("goals").items()) {
			Html members;
			for (const Json& member : goal.at("members").items()) members += html(R"(<li><span>{}</span><span class="grow"></span><span class="muted">中期目標 {}%</span></li>)", plain(member.at("repo")), plain(member.at("mediumTermTarget")));
			body += html(R"(<article class="card"><h3>{} {}</h3><p>{}</p><ul class="targets">{}</ul></article>)", color_mark(goal.at("accent")), plain(goal.at("title")), plain(goal.at("summary")), members);
		}
		body = body.empty() ? empty_note("公開目標はまだありません。") : html(R"(<div class="cards">{}</div>)", body);
	} catch (const Refused& refused) {
		body = html(R"(<p class="failure">公開目標を読み込めません: {}</p>)", refused.what());
	}
	return html(R"(<section><h2>📣 公開目標</h2>{}</section>)", body);
}

Html roadmap_view(const Visit& visit, const std::string& month) {
	Html body;
	try {
		body = lines_view(visit.get(address("/api/roadmaps", { { "month", month } })));
	} catch (const Refused& refused) {
		body = html(R"(<p class="failure">ロードマップを読めません: {}</p><p class="muted">LUDIARS_ROOT の下に roadmap-* リポが要ります (環境変数 LUDIARS_ROOT で場所を変えられます)。</p>)", refused.what());
	}
	return html(R"(<section><h2>🗺 事業ロードマップの進み</h2>{}</section>)", body);
}

}
