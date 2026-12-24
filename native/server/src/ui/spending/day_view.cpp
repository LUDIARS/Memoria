// Domain: web-frontend
#include "ui/spending/day_view.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "spending_log/analytics.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"
#include "ui/spending/spending_view.hpp"
#include "ui/worklog/log_page.hpp"

namespace memoria::server::ui::spending_screen {

using portus::Json;
using portus::Reply;

namespace {

//位置の記録と突き合わせた結果
Html stay_mark(const Json& stay) {
	const std::string& status = stay.at("status").as_string();
	const Json& meters = stay.at("distance_m");
	const std::string distance = meters.is_number() ? " (" + plain(meters) + " m)" : "";
	if (status == "confirmed_by_gps") return badge("📍 その時刻にそこにいた" + distance, "good");
	if (status == "time_matched") return badge("🕒 時刻だけ合う" + distance);
	if (status == "conflict") return badge("⚠ 別の場所にいた (通販か、後日の計上かもしれません)" + distance, "busy");
	return status == "no_gps" ? badge("位置の記録なし") : Html();
}

const Json& stay_of(const Json& days, const Json& record) {
	static const Json kNothingFound;
	for (const Json& day : days.items()) {
		for (const Json& entry : day.at("entries").items()) {
			if (entry.at("record_id") == record.at("id")) return entry;
		}
	}
	return kNothingFound;
}

Html bought_items(const Json& record) {
	const std::string& currency = record.at("currency").as_string();
	Html rows;
	for (const Json& item : record.at("items").items()) {
		const Json& quantity = item.at("quantity");
		rows += html(R"(<li>{} <span class="muted">{}{}</span></li>)", item.at("name").as_string(), money(item.at("price"), currency), quantity.as_number() > 0 ? " ×" + plain(quantity) : std::string());
	}
	return rows.empty() ? Html() : html(R"(<ul class="spending-items">{}</ul>)", rows);
}

Html record_row(const Json& record, const Json& stay, bool shows_items) {
	const Json& place = record.at("place");
	const Json& at = record.at("occurred_at");
	const std::string& map = place.at("google_maps_url").as_string();
	return html(R"(<li><div class="spending-head"><span class="time">{}</span><b>{}</b>{}<b class="amount">{}</b></div><div class="muted">{} · {} {}</div>{}{}</li>)", at.is_null() ? "--:--" : clock(at), shop_name(place.at("name")),
		web_link(map) ? outside_link(map, "地図") : Html(), money(record.at("amount"), record.at("currency").as_string()), spending_log::payment_label(record.at("payment")),
		spending_log::category_label(record.at("purchase_category").as_string()), stay_mark(stay),
		stay.at("enriched_place_name").as_string().empty() ? Html() : html(R"(<div class="muted">位置の記録に場所の名前が無いので、この店の名前を滞在に使えます。</div>)"), shows_items ? bought_items(record) : Html());
}

//通貨ごとの合計。混ぜて足さない
std::string total_text(const Json& records) {
	std::vector<std::pair<std::string, double>> totals;
	for (const Json& record : records.items()) {
		const std::string& currency = record.at("currency").as_string();
		const auto found = std::ranges::find(totals, currency, &std::pair<std::string, double>::first);
		if (found == totals.end()) totals.emplace_back(currency, record.at("amount").as_number());
		else found->second += record.at("amount").as_number();
	}
	std::ranges::sort(totals);
	std::string out = std::to_string(records.items().size()) + " 件";
	for (const auto& [currency, total] : totals) out += (out.ends_with("件") ? " · 合計 " : " / ") + money(total, currency);
	return out;
}

struct SpendingKind {
	std::string_view sub;
	std::string_view source;		//API の source_kind
	std::string_view nothing;
};

Reply show_day_of(const Visit& visit, const SpendingKind& kind) {
	const std::string date = worklog_screen::asked_date(visit);
	const Json records = visit.get(address("/api/spending-logs", { { "date_from", date }, { "date_to", date }, { "source_kind", kind.source } })).at("records");
	const Json stays = visit.get(address("/api/spending-logs/stays", { { "date_from", date }, { "date_to", date } })).at("days");
	Html rows;
	for (const Json& record : records.items()) rows += record_row(record, stay_of(stays, record), kind.source == "receipt");
	const Html list = rows.empty() ? html(R"({}<p class="empty"><a href="{}">💰 消費傾向</a> で、Quaestor から取り込めます。</p>)", empty_note(kind.nothing), Link(kTrendPath)) : html(R"(<ul class="rows">{}</ul>)", rows);
	return worklog_screen::show_day(visit, { kind.sub, date, total_text(records), list });
}

}

std::string money(const Json& amount, std::string_view currency) {
	return grouped(amount.as_number()) + " " + std::string(currency);
}

std::string shop_name(const Json& name) {
	return name.as_string().empty() ? "(店名不明)" : name.as_string();
}

Reply show_receipts(Visit& visit) {
	return show_day_of(visit, { "receipt", "receipt", "この日のレシートはありません。" });
}

Reply show_transactions(Visit& visit) {
	return show_day_of(visit, { "card", "transaction", "この日のクレカや口座の明細はありません。" });
}

}
