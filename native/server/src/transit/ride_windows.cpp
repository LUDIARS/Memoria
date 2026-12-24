// Domain: transit-rides
#include "transit/ride_windows.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "js/date_parse.hpp"

namespace memoria::server::transit {

namespace {

constexpr double kMinuteMs = 60'000;
constexpr double kTravelSpeedKmh = 25;			//徒歩と自転車を外し、バスと電車を拾う
constexpr double kSettledSpeedKmh = 5;
constexpr double kMinTravelMs = 3 * kMinuteMs;	//1 駅やバスの 1 区間が入る長さ
constexpr double kMinSettledMs = 3 * kMinuteMs;	//駅での停車 (1〜2 分) と、降りたのを分ける長さ

//読めない時刻が混ざれば NaN。どの比較も偽になるので、区間は作られない
double ms_between(const TrackPoint& from, const TrackPoint& to) {
	const auto start = js::parse_date(from.recorded_at);
	const auto end = js::parse_date(to.recorded_at);
	return start && end ? static_cast<double>(*end - *start) : std::nan("");
}

}

std::vector<RideWindow> find_ride_windows(std::span<const TrackPoint> points) {
	std::vector<RideWindow> found;
	const TrackPoint* last_settled = nullptr;
	const TrackPoint* travel_start = nullptr;
	const TrackPoint* settling_since = nullptr;		//動いた後で遅くなった最初の点。また速くなれば消す
	double max_speed = 0;
	for (const TrackPoint& point : points) {
		if (point.speed_kmh >= kSettledSpeedKmh) {
			settling_since = nullptr;
			if (point.speed_kmh < kTravelSpeedKmh) continue;
			if (!travel_start) travel_start = &point;
			max_speed = std::max(max_speed, point.speed_kmh);
			continue;
		}
		if (!travel_start) {
			last_settled = &point;
			continue;
		}
		if (!settling_since) settling_since = &point;
		if (!(ms_between(*settling_since, point) >= kMinSettledMs)) continue;
		if (const double travel_ms = ms_between(*travel_start, *settling_since); travel_ms >= kMinTravelMs) {
			found.push_back({ last_settled ? *last_settled : *travel_start, *settling_since, travel_start->recorded_at, max_speed, travel_ms });
		}
		last_settled = &point;
		travel_start = nullptr;
		settling_since = nullptr;
		max_speed = 0;
	}
	return found;
}

}
