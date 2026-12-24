// Domain: usage-trends
#pragma once
//位置の記録から見た、日ごとの歩いた距離・動いていた時間・外にいた場所
//  GPS は動いた時だけ点を打つので、点と点の間は「前の点の場所に居続けた」とみなす
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "geo/distance.hpp"

namespace memoria::server::trends {

//登録した場所 (work_locations)
struct Place {
	std::string name;
	geo::Point center;
	double radius_m = 0;
	bool is_home = false;
};

struct GpsFix {
	std::string recorded_at;		//UTC。"2026-05-16T02:36:06.000Z" と "2026-05-16 02:36:06" が混ざっている
	geo::Point at;
	std::optional<double> accuracy_m;
};

[[nodiscard]] std::vector<Place> registered_places(db::Database& db);
//本人の記録 (古い順)
[[nodiscard]] std::vector<GpsFix> recent_fixes(db::Database& db, double days, std::int64_t now_ms);

[[nodiscard]] portus::Json gps_walking(const std::vector<GpsFix>& fixes, const std::vector<Place>& places, double days, std::int64_t now_ms);

}
