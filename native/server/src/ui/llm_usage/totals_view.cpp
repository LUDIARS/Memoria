// Domain: web-frontend
#include "ui/llm_usage/totals_view.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

#include "ui/format.hpp"
#include "ui/llm_usage/usage_text.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::llm_screen {

using portus::Json;

namespace {

constexpr std::string_view kNoPrice = "料金不明";

double number_in(const Json& row, std::string_view key) {
	return row.at(key).as_number();
}

std::string count_in(const Json& row, std::string_view key) {
	return grouped(number_in(row, key));
}

Html model_row(const Json& row, const Html& name) {
	const double unpriced = number_in(row, "unpriced_responses");
	const bool has_price = unpriced < number_in(row, "responses");
	const auto cost = [&](std::string_view key) { return has_price ? usd(number_in(row, key)) : std::string(kNoPrice); };
	const auto cell = [](const std::string& value) { return html(R"(<td>{}</td>)", value); };
	Html cells = cell(count_in(row, "responses"));
	for (const char* key : { "input_tokens", "cache_read_tokens", "cache_write_5m_tokens", "cache_write_1h_tokens", "cache_write_unknown_tokens", "output_tokens" }) cells += cell(count_in(row, key));
	for (const char* key : { "cost_input_usd", "cost_cache_read_usd", "cost_cache_write_usd", "cost_output_usd" }) cells += cell(cost(key));
	return html(R"(<tr><th scope="row">{}</th>{}<td><b>{}</b>{}</td></tr>)", name, cells, cost("cost_usd"), unpriced > 0 && has_price ? html(R"(<small>料金不明 {} 件</small>)", grouped(unpriced)) : Html());
}

Html models_table(const Json& period) {
	Html rows;
	for (const Json& row : period.at("by_model").items()) {
		rows += model_row(row, html(R"(<span title="{}">{}</span><small>{}</small>)", row.at("cost_basis").as_string(), row.at("model").as_string(), row.at("provider").as_string()));
	}
	return html(R"(<div class="wide-table"><table class="numbers"><thead><tr><th>モデル</th><th>応答</th><th>入力</th><th>キャッシュから</th><th>キャッシュへ 5 分</th><th>キャッシュへ 1 時間</th><th>キャッシュへ (長さ不明)</th><th>出力</th>
<th>入力 $</th><th>キャッシュから $</th><th>キャッシュへ $</th><th>出力 $</th><th>合計 $</th></tr></thead><tbody>{}{}</tbody></table></div>)", rows, model_row(period.at("summary"), html(R"(<b>{}</b>)", "合計")));
}

Html credits_card(const Json& summary) {
	const Json& credits = summary.at("codex_credits");
	const double missing = number_in(summary, "codex_uncredited_responses");
	return number_card("Codex のクレジット", credits.is_number() ? grouped(credits.as_number()) : std::string(kNothing), missing > 0 ? "分からない応答 " + grouped(missing) + " 件" : std::string("ドルとは別の単位"));
}

std::string evidence(const Json& sources) {
	if (sources.as_string().empty()) return "手がかりなし";
	const std::string& written = sources.as_string();
	std::string out;
	for (std::size_t from = 0; from <= written.size();) {
		const std::size_t end = std::min(written.find(',', from), written.size());
		out += (out.empty() ? "" : " / ") + std::string(written.substr(from, end - from) == "declared-project" ? "指示に書いてあった作業対象" : "作業したフォルダ");
		from = end + 1;
	}
	return out;
}

}

Html today_panel(const Json& dashboard) {
	const Json& today = dashboard.at("today");
	return html(R"(<section class="panel"><h3>今日</h3><div class="number-cards">{}{}{}{}{}</div></section>)", number_card("費用の目安", usd(number_in(today, "cost_usd")), unpriced_note(today)),
		number_card("トークン", compact(number_in(today, "total_tokens")), "キャッシュを含む"), number_card("キャッシュが効いた割合", percent(today.at("cache_hit_rate"))), number_card("会話", count_in(today, "sessions")), number_card("応答", count_in(today, "contexts")));
}

Html total_panel(const Json& dashboard) {
	const Json& total = dashboard.at("total");
	const auto day = [&](const char* key) { return total.at(key).as_string().empty() ? std::string(kNothing) : total.at(key).as_string(); };
	return html(R"(<section class="panel"><h3>これまでの全部 <span class="muted">{} 〜 {}</span></h3><div class="number-cards">{}{}{}{}</div></section>)", day("date_from"), day("date_to"),
		number_card("費用の目安", usd(number_in(total, "cost_usd")), unpriced_note(total)), number_card("トークン", compact(number_in(total, "total_tokens"))), number_card("会話", count_in(total, "sessions")), number_card("応答", count_in(total, "contexts")));
}

Html period_panel(const Json& period, const LlmPlace& place) {
	const Json& summary = period.at("summary");
	return html(R"(<section class="panel"><h3>期間の集計</h3><form class="toolbar" method="get" action="{}" data-auto data-part="llm-numbers">{}{}
<input type="date" name="from" value="{}" required aria-label="はじめ">〜<input type="date" name="to" value="{}" required aria-label="おわり"><span class="muted">日本時間</span></form>
<div class="number-cards">{}{}{}{}</div>{}</section>)", Link(kPath), place.span.empty() ? Html() : hidden_field("span", place.span), place.start.empty() ? Html() : hidden_field("start", place.start),
		period.at("from").as_string(), period.at("to").as_string(), number_card("費用の目安", usd(number_in(summary, "cost_usd")), unpriced_note(summary)), number_card("応答", count_in(summary, "responses")),
		number_card("会話", count_in(period, "sessions_total"), "子エージェントは親に含む"), credits_card(summary), models_table(period));
}

std::string project_name(const Json& project) {
	return project.at("project_name").is_null() ? "分からない" : project.at("project_name").as_string();
}

std::string project_cost(const Json& project) {
	const double responses = number_in(project, "responses");
	return responses > 0 && number_in(project, "unpriced_responses") == responses ? std::string(kNoPrice) : usd(number_in(project, "cost_usd"));
}

Html projects_panel(const Json& projects) {
	Html rows;
	for (const Json& project : projects.items()) {
		rows += html(R"(<tr><th scope="row">{}</th><td><b>{}</b></td><td>{}</td><td>{}</td><td>{}</td><td>{}</td><td class="words-cell">{}</td></tr>)", project_name(project), project_cost(project), compact(number_in(project, "total_tokens")), count_in(project, "sessions"),
			count_in(project, "responses"), count_in(project, "unpriced_responses"), evidence(project.at("attribution_sources")));
	}
	const Html table = rows.empty() ? empty_note("この期間の記録はありません。")
		: html(R"(<div class="wide-table"><table class="numbers"><thead><tr><th>プロジェクト</th><th>費用の目安</th><th>トークン</th><th>会話</th><th>応答</th><th>料金不明の応答</th><th class="words-cell">どこから分かったか</th></tr></thead><tbody>{}</tbody></table></div>)", rows);
	return html(R"(<section class="panel"><h3>プロジェクトごと</h3>{}<p class="muted">上で選んだ期間を、作業の対象ごとに分けています。途中で対象が変わった会話は応答ごとに分けるので、会話の数を足すと全体より多くなります。「分からない」の費用も全体に入っています。</p></section>)", table);
}

}
