// Domain: furusato-gifts
#include "furusato/arrival_notice.hpp"

#include <cmath>
#include <optional>
#include <string>

#include <portus/json.hpp>
#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::furusato {

using portus::Json;

namespace {

constexpr int kFollowUpDays = 14;
constexpr double kDayMs = 24.0 * 60 * 60 * 1000;

//着いた印が無く、発送の予定が始まっていて、1 回目か 2 回目の知らせがまだのもの
Json waiting_gifts(db::Database& db, const std::string& today, const std::string& follow_up_until) {
	return db::select_all(db, R"sql(SELECT * FROM plugin_furusato_nozei_gifts
      WHERE arrived_at IS NULL AND expected_ship_start IS NOT NULL AND expected_ship_start <= ?
        AND (notified_at IS NULL OR (reminded_at IS NULL AND expected_ship_end IS NOT NULL AND expected_ship_end <= ?)))sql", { today, follow_up_until });
}

//日付として読めなければ false
bool has_waited_long(const std::string& ship_end, const std::string& today) {
	const std::optional<std::int64_t> from = js::parse_date(ship_end + "T00:00:00");
	const std::optional<std::int64_t> to = js::parse_date(today + "T00:00:00");
	return from && to && std::round(static_cast<double>(*to - *from) / kDayMs) >= kFollowUpDays;
}

}

std::size_t announce_arrivals(db::SharedDatabase& database, const Announce& announce, std::int64_t now_ms) {
	const std::string today = js::local_date(now_ms);
	const Json gifts = database.with([&](db::Database& db) { return waiting_gifts(db, today, js::local_date_shifted(now_ms, -kFollowUpDays)); });
	std::size_t count = 0;
	for (const Json& gift : gifts.items()) {
		const bool is_first = gift.at("notified_at").is_null();
		if (!is_first && !has_waited_long(gift.at("expected_ship_end").as_string(), today)) continue;
		const std::string name = "🎁 ふるさと納税「" + gift.at("municipality").as_string() + " " + gift.at("product_name").as_string() + "」が";
		if (!announce(name + (is_first ? "発送時期です。到着を確認してください。" : "発送予定期間を過ぎても未到着チェックのままです。到着していれば記録してください。"))) continue;
		const std::string now = portus::iso_time(now_ms);
		database.with([&](db::Database& db) {
			db::execute(db, is_first ? "UPDATE plugin_furusato_nozei_gifts SET notified_at = ?, updated_at = ? WHERE id = ?" : "UPDATE plugin_furusato_nozei_gifts SET reminded_at = ?, updated_at = ? WHERE id = ?",
				{ now, now, gift.at("id") });
		});
		++count;
	}
	return count;
}

}
