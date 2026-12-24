// Domain: location-and-presence
#pragma once
//gps_locations の読み書き (server/db.ts と routes/location.ts)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "locations/fix.hpp"

namespace memoria::server::locations {

//これより近い点は、GPS の揺れとみなして「止まっている」に数える
inline constexpr double kStationaryM = 50;

//止まっている間の点は、始めと終わりの 2 行だけにする
Stored insert(db::Database& db, const Fix& fix);

struct Range {
	std::optional<std::string> from;
	std::optional<std::string> to;
	std::optional<std::string> device_id;
};

[[nodiscard]] portus::Json list_range(db::Database& db, const Range& range);
[[nodiscard]] portus::Json list_for_date(db::Database& db, const std::string& date);
[[nodiscard]] portus::Json transit_rides_for_date(db::Database& db, const std::string& date);
[[nodiscard]] portus::Json list_days(db::Database& db, double limit);
[[nodiscard]] portus::Json latest(db::Database& db);
//新しい順
[[nodiscard]] portus::Json newest(db::Database& db, const std::optional<std::string>& device_id, double limit);

//消した行の数
std::int64_t remove_older_than(db::Database& db, const std::string& older_than);
//名前を調べて失敗した点を、まだ調べていないことにする。直した行の数
std::int64_t forget_failed_places(db::Database& db);

}
