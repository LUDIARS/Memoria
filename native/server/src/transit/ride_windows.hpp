// Domain: transit-rides
#pragma once
//速さの記録から、乗り物で動いていた区間を探す (server/lib/transit-detect.ts の detectWindows)
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "geo/distance.hpp"

namespace memoria::server::transit {

struct TrackPoint {
	std::int64_t id = 0;
	std::string recorded_at;
	geo::Point at;
	double speed_kmh = 0;		//分からなければ 0 (止まっている扱い)
};

struct RideWindow {
	TrackPoint from;			//動き出す前に、最後に落ち着いていた点
	TrackPoint to;				//降りて落ち着いた、最初の点
	std::string departed_at;	//速くなった最初の点の時刻
	double max_speed_kmh = 0;
	double duration_ms = 0;
};

//points は古い順。まだ降りていない区間は返さない
[[nodiscard]] std::vector<RideWindow> find_ride_windows(std::span<const TrackPoint> points);

}
