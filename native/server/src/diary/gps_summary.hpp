// Domain: memo-and-diary
#pragma once
//1 日の位置の記録: 点の数・概算の距離・いた範囲・動いていた時間帯。滞在した場所は推測しない
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

struct GpsPoint {
	std::string device;			//無ければ空
	std::string recorded_at;
	double latitude = 0;
	double longitude = 0;
	double accuracy_m = 0;		//無ければ 0
	double samples = 1;			//圧縮で 1 点にまとめた、もとの点の数
};

[[nodiscard]] std::vector<GpsPoint> gps_points_on(db::Database& db, const std::string& date);

//points は時刻の順
[[nodiscard]] portus::Json summarize_gps(const std::vector<GpsPoint>& points);

}
