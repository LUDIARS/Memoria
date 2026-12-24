// Domain: memo-and-diary
#include "diary/gps_summary.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <unordered_map>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

#include "diary/stored_time.hpp"
#include "geo/distance.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr double kMaxAccuracyM = 200;		//これ以上ぼやけた点までの距離は足さない
constexpr std::size_t kHours = 24;
constexpr int kCoordinateDigits = 5;

//Number(value.toFixed(5))
double shortened(double value) {
	return portus::js_number(lapilli::js_math::js_to_fixed(value, kCoordinateDigits)).value_or(value);
}

class Range {
public:
	void add(double value) {
		min_ = std::min(min_, value);
		max_ = std::max(max_, value);
	}
	[[nodiscard]] Json ends() const { return Json::array({ shortened(min_), shortened(max_) }); }
	[[nodiscard]] double middle() const { return shortened((min_ + max_) / 2); }

private:
	double min_ = std::numeric_limits<double>::infinity();
	double max_ = -std::numeric_limits<double>::infinity();
};

//距離は端末ごとに測って足す。混ぜると、離れた 2 台の間を行き来したことになる
double travelled_m(const std::vector<GpsPoint>& points) {
	struct Track {
		double meters = 0;
		const GpsPoint* previous = nullptr;
	};
	std::vector<Track> tracks;
	std::unordered_map<std::string, std::size_t> positions;
	for (const GpsPoint& point : points) {
		const auto [found, added] = positions.try_emplace(point.device.empty() ? "(none)" : point.device, tracks.size());
		if (added) tracks.emplace_back();
		Track& track = tracks[found->second];
		if (track.previous && point.accuracy_m < kMaxAccuracyM) {
			track.meters += geo::meters_between({ track.previous->latitude, track.previous->longitude }, { point.latitude, point.longitude });
		}
		track.previous = &point;
	}
	double total = 0;
	for (const Track& track : tracks) total += track.meters;
	return total;
}

Json nothing_recorded() {
	return Json::object({
		{ "points", 0 }, { "raw_publishes", 0 }, { "compressed_segments", 0 }, { "devices", Json::array() }, { "distance_meters", 0 },
		{ "bbox", Json() }, { "midpoint", Json() }, { "hours", Json::array() }, { "first_at", Json() }, { "last_at", Json() },
	});
}

}

std::vector<GpsPoint> gps_points_on(db::Database& db, const std::string& date) {
	std::vector<GpsPoint> points;
	db.prepare(R"sql(
		SELECT device_id, recorded_at, lat, lon, accuracy_m, samples_count
		FROM gps_locations
		WHERE user_id = 'me' AND date(recorded_at, 'localtime') = ?
		ORDER BY recorded_at ASC)sql")
		.bind_all(date).for_each([&](const auto& row) {
			points.push_back({
				.device = row.column_is_null(0) ? "" : row.column_text(0), .recorded_at = row.column_text(1),
				.latitude = row.column_double(2), .longitude = row.column_double(3),
				.accuracy_m = row.column_is_null(4) ? 0 : row.column_double(4), .samples = row.column_is_null(5) ? 1 : row.column_double(5),
			});
		});
	return points;
}

Json summarize_gps(const std::vector<GpsPoint>& points) {
	if (points.empty()) return nothing_recorded();
	std::vector<std::string> devices;
	std::array<bool, kHours> active{};
	Range latitudes;
	Range longitudes;
	double raw_publishes = 0;
	double compressed_segments = 0;
	for (const GpsPoint& point : points) {
		if (!point.device.empty() && std::ranges::find(devices, point.device) == devices.end()) devices.push_back(point.device);
		latitudes.add(point.latitude);
		longitudes.add(point.longitude);
		if (const std::optional<int> hour = local_hour(point.recorded_at)) active[static_cast<std::size_t>(*hour)] = true;
		raw_publishes += point.samples > 0 ? point.samples : 1;
		if (point.samples > 1) compressed_segments += 1;
	}
	Json names = Json::array();
	for (const std::string& device : devices) names.push_back(device);
	Json hours = Json::array();
	for (std::size_t hour = 0; hour < kHours; ++hour) {
		if (active[hour]) hours.push_back(hour);
	}
	return Json::object({
		{ "points", points.size() }, { "raw_publishes", raw_publishes }, { "compressed_segments", compressed_segments }, { "devices", std::move(names) },
		{ "distance_meters", lapilli::js_math::js_round(travelled_m(points)) },
		{ "bbox", Json::object({ { "lat", latitudes.ends() }, { "lon", longitudes.ends() } }) },
		{ "midpoint", Json::object({ { "lat", latitudes.middle() }, { "lon", longitudes.middle() } }) },
		{ "hours", std::move(hours) }, { "first_at", points.front().recorded_at }, { "last_at", points.back().recorded_at },
	});
}

}
