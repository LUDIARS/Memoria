// Domain: web-frontend
#include "ui/llm_usage/history_view.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "ui/chart.hpp"
#include "ui/format.hpp"
#include "ui/llm_usage/usage_text.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::llm_screen {

using portus::Json;

namespace {

std::string change_text(const Json& delta) {
	if (!delta.is_number()) return "前と比べられません";
	return delta.as_number() == 0 ? "前と同じ" : (delta.as_number() > 0 ? "+" : "") + plain(delta);
}

Html inventory_card(const char* label, const Json& metric) {
	return number_card(label, metric.at("value").is_number() ? grouped(metric.at("value").as_number()) : std::string(kNothing), change_text(metric.at("delta")));
}

Html local_models(const Json& runtimes) {
	Html rows;
	for (const Json& runtime : runtimes.items()) {
		std::string models;
		for (const Json& model : runtime.at("models").items()) models += (models.empty() ? "" : ", ") + plain(model.at("id"));
		const bool can_use = runtime.at("available").as_bool();
		const std::string& configured = runtime.at("configuredModel").as_string();
		rows += html(R"(<li>{} <b>{}</b> <span class="muted">{}</span></li>)", badge(can_use ? "使えます" : "つながりません", can_use ? "good" : "bad"), configured.empty() ? "モデルの指定なし" : configured, models.empty() ? "モデルの一覧なし" : models);
	}
	return rows.empty() ? html(R"(<p class="muted">手元の LLM は設定していません。</p>)") : html(R"(<h4>手元の LLM</h4><ul class="rows">{}</ul>)", rows);
}

}

Html weekly_panel(const Json& weeks) {
	std::vector<Bar> bars;
	for (const Json& week : weeks.items()) {
		const double cost = week.at("cost_usd").as_number();
		bars.push_back({ .label = week.at("week").as_string(), .value = cost, .text = usd(cost) + " · " + compact(week.at("tokens").as_number()) + " トークン" });
	}
	return html(R"(<section class="panel"><h3>週ごとの費用の目安</h3>{}</section>)", bars.empty() ? empty_note("「ログを更新」を押すと、週ごとの記録がたまります。") : bar_list(bars));
}

Html daily_panel(const Json& days) {
	constexpr std::size_t kShownDays = 31;
	Html rows;
	for (std::size_t at = 0; at < std::min(kShownDays, days.items().size()); ++at) {
		const Json& day = days.items()[at];
		rows += html(R"(<tr><th scope="row">{}</th><td><b>{}</b></td><td>{}</td><td>{}</td><td>{}</td><td>{}</td></tr>)", calendar_day(day.at("date").as_string()), usd(day.at("cost_usd").as_number()), compact(day.at("total_tokens").as_number()),
			percent(day.at("cache_hit_rate")), grouped(day.at("sessions").as_number()), grouped(day.at("contexts").as_number()));
	}
	const Html table = rows.empty() ? empty_note("記録はまだありません。")
		: html(R"(<div class="wide-table"><table class="numbers"><thead><tr><th>日付</th><th>費用の目安</th><th>トークン</th><th>キャッシュ</th><th>会話</th><th>応答</th></tr></thead><tbody>{}</tbody></table></div>)", rows);
	return html(R"(<section class="panel"><h3>日ごと</h3>{}</section>)", table);
}

Html inventory_panel(const Json& history) {
	if (history.items().empty()) return html(R"(<section class="panel"><h3>手元の道具</h3>{}</section>)", empty_note("まだ数えていません。「ログを更新」で数えます。"));
	const Json& latest = history.items().front();
	return html(R"(<section class="panel"><h3>手元の道具 <span class="muted">{}</span></h3><div class="number-cards">{}{}{}{}</div>{}</section>)", latest.at("date").as_string(), inventory_card("スキル", latest.at("skills")),
		inventory_card("記憶", latest.at("memories")), inventory_card("Genius のカード", latest.at("genius_cards")), inventory_card("判断の記録", latest.at("judgment_logs")), local_models(latest.at("local_llms")));
}

}
