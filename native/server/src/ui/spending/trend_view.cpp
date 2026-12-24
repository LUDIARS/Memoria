// Domain: web-frontend
#include "ui/spending/trend_view.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/chart.hpp"
#include "ui/format.hpp"
#include "ui/markdown.hpp"
#include "ui/parts.hpp"
#include "ui/spending/spending_view.hpp"
#include "ui/worklog/log_page.hpp"

namespace memoria::server::ui::spending_screen {

using portus::Json;
using portus::Reply;

namespace {

std::string percent(const Json& share) {
	return plain(std::round(share.as_number() * 100)) + "%";
}

struct Analytics {
	Json numbers;
	std::vector<std::string> currencies;
};

Analytics analytics_in(const Visit& visit, const std::string& currency) {
	const Json found = visit.get(address("/api/spending-logs/analytics", { { "currency", currency } }));
	Analytics out{ .numbers = found.at("analytics"), .currencies = {} };
	for (const Json& one : found.at("currencies").items()) out.currencies.push_back(one.as_string());
	return out;
}

//選んでいた通貨の記録がもう無ければ、いちばん多い通貨にする
Analytics read_analytics(const Visit& visit) {
	const std::string asked = visit.query("currency");
	Analytics found = analytics_in(visit, asked);
	if (asked.empty() || found.currencies.empty() || std::ranges::contains(found.currencies, asked)) return found;
	return analytics_in(visit, found.currencies.front());
}

Html currency_choice(const Analytics& analytics) {
	if (analytics.currencies.size() <= 1) return {};
	std::vector<Choice> items;
	for (const std::string& currency : analytics.currencies) items.push_back({ currency, currency });
	return html(R"(<form class="inline" method="get" action="{}" data-auto data-part="screen"><label>通貨 <select name="currency">{}</select></label></form>)", Link(kTrendPath), choices(items, analytics.numbers.at("currency").as_string()));
}

Html fetch_panel() {
	return html(R"(<details class="panel"><summary>Quaestor から取り込む</summary><form class="toolbar log-fetch" method="post" action="/ui/worklog/spending/fetch" data-part="screen">
<label>はじめ <input type="date" name="from"></label><label>おわり <input type="date" name="to"></label><button data-while="取り込んでいます…">取り込む</button></form>
<p class="muted">日付を選ばなければ、今日までの 30 日を取り込みます。選んだ期間の記録は、Quaestor のものに入れ替わります。</p></details>)");
}

Html buckets(std::string_view title, const Json& groups, const std::string& currency) {
	std::vector<Bar> bars;
	for (const Json& group : groups.items()) {
		bars.push_back({ .label = group.at("label").as_string(), .value = group.at("amount").as_number(), .text = money(group.at("amount"), currency) + " (" + plain(group.at("count")) + " 件 / " + percent(group.at("share")) + ")" });
	}
	return bars.empty() ? Html() : html(R"(<section class="panel"><h3>{}</h3>{}</section>)", title, bar_list(bars));
}

Html months_panel(const Json& months, const std::string& currency) {
	std::vector<Bar> bars;
	for (const Json& month : months.items()) bars.push_back({ .label = month.at("month").as_string(), .value = month.at("amount").as_number(), .text = money(month.at("amount"), currency) + " (" + plain(month.at("count")) + " 件)" });
	return html(R"(<section class="panel"><h3>月ごと</h3>{}</section>)", bar_list(bars));
}

Html repeated_panel(const Json& charges, const std::string& currency) {
	Html rows;
	for (const Json& charge : charges.items()) rows += html(R"(<li>{} <span class="muted">{} × {} ヶ月</span></li>)", shop_name(charge.at("place_name")), money(charge.at("amount"), currency), charge.at("months").items().size());
	return html(R"(<section class="panel"><h3>定期的な支払いらしいもの</h3>{}</section>)", rows.empty() ? empty_note("見つかっていません。") : html(R"(<ul class="rows">{}</ul>)", rows));
}

Html unusual_panel(const Json& records, const std::string& currency) {
	Html rows;
	for (const Json& record : records.items()) rows += html(R"(<li><span class="time">{}</span> {} <span class="muted">{}</span></li>)", record.at("date").as_string(), shop_name(record.at("place_name")), money(record.at("amount"), currency));
	return html(R"(<section class="panel"><h3>いつもより大きい支出</h3>{}</section>)", rows.empty() ? empty_note("見つかっていません。") : html(R"(<ul class="rows">{}</ul>)", rows));
}

std::string against_last_month(const Json& change, const std::string& currency) {
	if (change.is_null()) return std::string(kNothing);
	return (change.at("delta_amount").as_number() >= 0 ? "+" : "") + money(change.at("delta_amount"), currency) + " (" + percent(change.at("delta_ratio")) + ")";
}

Html numbers_part(const Json& numbers) {
	if (!(numbers.at("record_count").as_number() > 0)) return empty_note("この期間の支出の記録はありません。上の「Quaestor から取り込む」で取り込めます。");
	const std::string& currency = numbers.at("currency").as_string();
	return html(R"(<section class="panel spending-total"><span class="muted">{} 〜 {}</span><span>合計 <b>{}</b></span><span>1 日の平均 <b>{}</b></span><span>前の月より <b>{}</b></span></section>
<div class="halves">{}{}{}{}{}{}</div>)", numbers.at("date_from").as_string(), numbers.at("date_to").as_string(), money(numbers.at("total_amount"), currency), money(numbers.at("daily_average"), currency),
		against_last_month(numbers.at("month_over_month"), currency), buckets("分類ごと", numbers.at("by_purchase_category"), currency), buckets("支払い方ごと", numbers.at("by_payment"), currency),
		buckets("よく使う店", numbers.at("by_place"), currency), months_panel(numbers.at("monthly_totals"), currency), repeated_panel(numbers.at("recurring_charges"), currency), unusual_panel(numbers.at("outliers"), currency));
}

//いちばん新しいもの。助言は作ったときの期間の話なので、上の集計と期間が違えば断る
Html latest_report(const Json& reports, const Json& numbers) {
	const std::vector<Json>& items = reports.items();
	const auto found = std::ranges::find_if(items, [&](const Json& report) { return report.at("currency") == numbers.at("currency"); });
	if (found == items.end()) return empty_note("まだ助言はありません。");
	const Json& report = *found;
	const bool is_same_period = report.at("date_from") == numbers.at("date_from") && report.at("date_to") == numbers.at("date_to");
	return html(R"({}<p class="muted">{} 〜 {} · {} / {} · {}</p><div class="spending-advice">{}</div>)", is_same_period ? Html() : html(R"(<p class="muted">⚠ 上の集計とは別の期間についての助言です。</p>)"),
		report.at("date_from").as_string(), report.at("date_to").as_string(), report.at("provider_label").as_string(), report.at("model").as_string(), date_time(report.at("generated_at")), markdown(report.at("advice_markdown").as_string()));
}

Html advice_panel(const Json& advice, const Json& numbers) {
	const Json& settings = advice.at("settings");
	const bool has_consent = settings.at("consent").as_bool();
	const std::string base = kTrendPath;
	const Html consent = action_button({ .action = base + "/consent", .label = has_consent ? "同意を取り消す" : "支出の記録を渡すことに同意する", .fields = { { "consent", has_consent ? "" : "1" } }, .part = "screen" });
	const Html ask = has_consent ? action_button({ .action = base + "/advice", .label = "助言を作る", .style = "", .fields = { { "currency", numbers.at("currency").as_string() } }, .part = "screen", .waiting = "作っています… (手元の LLM)" }) : Html();
	return html(R"(<section class="panel"><h3>💡 手元の LLM の助言</h3><p>{}</p><p class="muted">送り先は、この PC の中の {} ({}) だけです。クラウドの LLM へは送りません。取り消すと、記録は日記にだけ使う扱いに戻ります。</p><div class="actions">{}{}</div>{}</section>)",
		has_consent ? "支出の記録を、手元の LLM に渡すことに同意しています。" : "同意すると、支出の記録を手元の LLM に渡して助言を作れます。", settings.at("base_url").as_string(), settings.at("model").as_string(), ask, consent, latest_report(advice.at("reports"), numbers));
}

}

Reply show_trend(Visit& visit) {
	const Analytics analytics = read_analytics(visit);
	return visit.show(worklog_screen::plain_page("spending", html(R"(<div class="toolbar"><h2>💰 消費傾向</h2><span class="grow"></span>{}</div>{}{}{})",
		currency_choice(analytics), fetch_panel(), numbers_part(analytics.numbers), advice_panel(visit.get("/api/spending-logs/advice"), analytics.numbers))));
}

Reply fetch_records(Visit& visit) {
	Json range = Json::object();
	for (const auto& [field, key] : { std::pair{ "from", "date_from" }, std::pair{ "to", "date_to" } }) {
		if (const std::string date = visit.form().trimmed(field); !date.empty()) range.set(key, date);
	}
	const Json done = visit.send("POST", "/api/spending-logs/sync", range);
	return visit.back(kTrendPath, done.at("date_from").as_string() + " 〜 " + done.at("date_to").as_string() + " を取り込みました (" + plain(done.at("inserted_or_updated")) + " 件。無くなっていた " + plain(done.at("removed")) + " 件は消しました)");
}

Reply change_consent(Visit& visit) {
	const bool has_consent = visit.form().text("consent") == "1";
	visit.send("PUT", "/api/spending-logs/advice/settings", Json::object({ { "consent", has_consent } }));
	return visit.back(kTrendPath, has_consent ? "同意を記録しました" : "同意を取り消しました");
}

Reply ask_advice(Visit& visit) {
	visit.send("POST", "/api/spending-logs/advice", Json::object({ { "currency", visit.form().text("currency") } }));
	return visit.back(kTrendPath, "助言を作りました");
}

}
