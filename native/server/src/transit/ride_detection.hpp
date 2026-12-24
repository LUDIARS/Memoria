// Domain: transit-rides
#pragma once
//GPS の記録から乗車を見つけて、transit_rides に足す (server/lib/transit-detect.ts の runDetection)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/shared_database.hpp"

namespace memoria::server::transit {

struct DetectionResult {
	double scanned = 0;
	double windows = 0;
	double inserted = 0;
	double station_resolved = 0;
	double skipped_dup = 0;		//前に見つけて、もう記録してある区間
};
[[nodiscard]] portus::Json to_json(const DetectionResult& result);

//since (ISO) からの分を見る。空なら全部。両端の駅が分からない区間は記録しない
DetectionResult detect_rides(db::SharedDatabase& database, const std::string& since);

//今から hours 時間前 (ISO)
[[nodiscard]] std::string hours_ago(double hours);

}
