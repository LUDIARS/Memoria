// Domain: web-frontend
#include "ui/diary/day_work_view.hpp"

#include <algorithm>
#include <functional>
#include <string_view>
#include <utility>
#include <vector>

#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/chart.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

constexpr std::size_t kMaxContentUnits = 240;
constexpr std::size_t kMaxReferenceUnits = 12;

std::string counts_text(const Json& counts) {
	std::string out;
	for (const auto& [kind, count] : counts.members()) out += (out.empty() ? "" : " / ") + kind + ": " + plain(count);
	return out;
}

Html session_row(const Json& session) {
	const bool is_home = session.at("is_home").as_bool();
	const std::string& name = session.at("workplace_name").as_string();
	const std::string counts = counts_text(session.at("activity_counts"));
	return html(R"(<li>{}〜{} <span class="muted">({})</span> {} {} {}</li>)", clock(session.at("started_at")), clock(session.at("ended_at")), minutes(session.at("duration_min").as_number()),
		is_home ? "🏠 自宅" : "🏢 " + (name.empty() ? std::string("(名前なし)") : name), session.at("is_working").as_bool() ? badge("仕事中", "good") : badge("休息"),
		is_home && !counts.empty() ? html(R"(<span class="muted">{}</span>)", counts) : Html());
}

Html sessions_panel(const Visit& visit, const std::string& date) {
	const Json sessions = visit.get(address("/api/work-sessions", { { "date", date } }));
	double worked = 0;
	Html rows;
	for (const Json& session : sessions.at("items").items()) {
		if (session.at("is_working").as_bool()) worked += session.at("duration_min").as_number();
		rows += session_row(session);
	}
	const std::string total = worked > 0 ? "合計 " + minutes(worked) : "作業場所にはいましたが、自宅で開発活動が無かったので、仕事中とはみなしていません。";
	const Html body = rows.empty() ? empty_note("登録した作業場所に 1 時間以上いた記録はありません。") : html(R"(<p>{}</p><ul class="plain-list">{}</ul>)", total, rows);
	return html(R"(<section class="panel"><h3>仕事中の時間 (GPS と行動ログ)</h3>{}</section>)", body);
}

std::string_view kind_label(std::string_view kind) {
	if (kind == "git_commit") return "git";
	return kind == "claude_code_prompt" ? "CC" : kind;
}

std::string activity_total(const Json& activity, std::size_t total) {
	std::string parts;
	const auto add = [&](const char* kind, const char* label) {
		const double count = activity.at("kinds").at(kind).as_number();
		if (count > 0) parts += (parts.empty() ? "" : " / ") + std::string(label) + " " + grouped(count) + " 件";
	};
	add("git_commit", "git commit");
	add("claude_code_prompt", "Claude Code 指示");
	return "合計 " + grouped(static_cast<double>(total)) + " 件" + (parts.empty() ? "" : " (" + parts + ")");
}

Html activity_panel(const std::string& date, const Json& activity) {
	const auto total = static_cast<std::size_t>(std::max(0.0, activity.at("total").as_number()));
	const Html body = total == 0 ? empty_note("この日の活動 (git commit / Claude Code 指示) は記録されていません。")
		: html(R"(<p class="muted">{}</p>{})", activity_total(activity, total), activity_list(date, activity.at("items"), 0, total));
	return html(R"(<section class="panel wide"><h3>🛠 開発活動</h3>{}</section>)", body);
}

//コミットの並びを、リポごとの数にする。多い順
Json by_repo(const Json& commits) {
	std::vector<std::pair<std::string, double>> counts;
	for (const Json& commit : commits.items()) {
		const std::string repo = plain(commit.at("repo"));
		const auto found = std::ranges::find(counts, repo, &std::pair<std::string, double>::first);
		if (found == counts.end()) counts.emplace_back(repo, 1);
		else found->second += 1;
	}
	std::ranges::stable_sort(counts, std::ranges::greater{}, &std::pair<std::string, double>::second);
	Json out = Json::array();
	for (const auto& [repo, count] : counts) out.push_back(Json::object({ { "repo", repo }, { "count", count } }));
	return out;
}

}

Html commit_rows(const Json& repos) {
	std::vector<Bar> bars;
	for (const Json& repo : repos.items()) bars.push_back({ .label = plain(repo.at("repo")), .value = repo.at("count").as_number(), .text = plain(repo.at("count")) + " 件" });
	return bars.empty() ? empty_note("コミットの記録はありません。") : bar_list(bars);
}

Html commits_part(const DiaryPlace& place, const Json& entry, const WritingState& state) {
	const Json& found = entry.at("github_commits");
	const std::string& error = found.at("error").as_string();
	const Json repos = by_repo(found.at("commits"));
	const Html body = repos.items().empty() && !error.empty() ? html(R"(<p class="failure">GitHub: {}</p>)", error) : commit_rows(repos);
	return html(R"(<section id="diary-commits" class="panel" data-refresh="{}" data-chain="{}" data-from="{}"><h3>GitHub のコミット (リポごと)</h3>{}</section>)",
		state.writing.seconds, state.writing.chains, place.address(kProgressPath), body);
}

Html activity_list(const std::string& date, const Json& items, std::size_t offset, std::size_t total) {
	Html rows;
	for (const Json& item : items.items()) {
		const std::string& reference = item.at("ref_id").as_string();
		const std::string& content = item.at("content").as_string();
		rows += html(R"(<li><span class="time">{}</span> {} <span class="muted">{} {}</span>{}</li>)", clock(item.at("occurred_at")), badge(kind_label(item.at("kind").as_string()), item.at("kind") == Json("git_commit") ? "good" : "plain"),
			item.at("source").as_string(), js::slice_units(reference, kMaxReferenceUnits), content.empty() ? Html() : html(R"(<p>{}</p>)", js::slice_units(content, kMaxContentUnits)));
	}
	const std::size_t shown = offset + items.items().size();
	const std::string next = address(std::string(kPath) + "/" + path_part(date) + "/activity", { { "offset", std::to_string(shown) } });
	const Html more = items.items().size() < total ? more_bar({ .list = "day-activity", .next = next, .shown = shown, .total = total }) : Html();
	return html(R"(<ul id="day-activity" class="plain-list">{}</ul>{})", rows, more);
}

Html work_view(const Visit& visit, const DiaryPlace& place, const Json& entry, const WritingState& state) {
	return html(R"(<div class="materials">{}{}{}</div>)", sessions_panel(visit, place.day), commits_part(place, entry, state), activity_panel(place.day, entry.at("live_metrics").at("activity")));
}

}
