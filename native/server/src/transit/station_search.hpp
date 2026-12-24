// Domain: transit-rides
#pragma once
//手元の駅の一覧から、名前で候補を探す (server/lib/transit-stations-seed.ts の searchStationsLocal)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "geo/distance.hpp"

namespace memoria::server::transit {

struct StationQuery {
	std::string name;				//名前の一部。前後の空白は見ない
	std::optional<geo::Point> origin{};	//あれば、近い順
	double limit = 20;				//1〜50 に丸める
};

//名前の始まりが合うもの → 路線の端の駅 → 近いもの、の順。
//[{ name, prefecture, lines, lat, lon, is_terminal, distance_m? }]
[[nodiscard]] portus::Json find_stations(db::Database& db, const StationQuery& query);

//いちばん新しい位置
[[nodiscard]] std::optional<geo::Point> latest_position(db::Database& db);

}
