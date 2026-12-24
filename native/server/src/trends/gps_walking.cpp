// Domain: usage-trends
#include "trends/gps_walking.hpp"

#include <algorithm>
#include <string_view>
#include <unordered_map>
#include <utility>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

#include "js/local_time.hpp"
#include "trends/day_series.hpp"
#include "trends/tally.hpp"

namespace memoria::server::trends {

using portus::Json;

namespace {

constexpr double kMinuteMs = 60'000;
constexpr double kMaxMovingGapMs = 10 * kMinuteMs;			//これより空いた 2 点からは、速さを決めない
constexpr double kMaxDwellGapMs = 12 * 60 * kMinuteMs;		//これより空いたら、記録が抜けたとみなす
constexpr double kMaxAccuracyM = 200;						//これ以上ぼやけた点は使わない
constexpr double kMinMovingSpeed = 0.5;						//m/s。これより遅ければ、止まっている
constexpr double kMaxWalkingSpeed = 3.5;					//これより速ければ、乗り物
constexpr double kDefaultRadiusM = 100;

enum class Kind { home, place, unknown };

struct Whereabouts {
	Kind kind = Kind::unknown;
	std::string place;
};

struct Day {
	double distance_m = 0;
	double walking_distance_m = 0;
	double walking_ms = 0;
	double travel_ms = 0;
	double home_ms = 0;
	double away_moving_ms = 0;
	double away_unknown_ms = 0;
	Tally<double> away_places_ms;
};

struct Fix {
	std::int64_t time_ms = 0;
	std::string day;
	geo::Point at;
	bool is_accurate = false;
	Whereabouts whereabouts;
};

std::optional<std::int64_t> time_of(std::string_view recorded_at) {
	if (recorded_at.ends_with('Z') || recorded_at.ends_with('z')) recorded_at.remove_suffix(1);
	return js::parse_utc(recorded_at);
}

//自宅 → ほかの場所 (いちばん近いもの) の順に当てはめる
Whereabouts locate(const geo::Point& at, const std::vector<Place>& places) {
	const auto home = std::ranges::find_if(places, &Place::is_home);
	if (home != places.end() && geo::meters_between(at, home->center) <= home->radius_m) return { Kind::home, "" };
	const Place* nearest = nullptr;
	double nearest_m = 0;
	for (const Place& place : places) {
		if (place.is_home) continue;
		const double distance = geo::meters_between(at, place.center);
		if (distance > place.radius_m || (nearest && distance >= nearest_m)) continue;
		nearest = &place;
		nearest_m = distance;
	}
	if (!nearest || nearest->name.empty()) return {};
	return { Kind::place, nearest->name };
}

void add_dwell(Day& day, const Whereabouts& whereabouts, double ms) {
	switch (whereabouts.kind) {
	case Kind::home: day.home_ms += ms; break;
	case Kind::place: day.away_places_ms[whereabouts.place] += ms; break;
	case Kind::unknown: day.away_unknown_ms += ms; break;
	}
}

//同じ日の、続いた 2 点の間
void add_gap(Day& day, const Fix& from, const Fix& to) {
	const auto gap_ms = static_cast<double>(to.time_ms - from.time_ms);
	const double distance = geo::meters_between(from.at, to.at);
	const double speed = distance / (gap_ms / 1000);
	const bool is_short = gap_ms <= kMaxMovingGapMs;
	const bool is_moving = is_short && speed >= kMinMovingSpeed;
	if (is_short) day.distance_m += distance;
	if (is_moving) {
		day.travel_ms += gap_ms;
		day.away_moving_ms += gap_ms;
		if (speed <= kMaxWalkingSpeed) {
			day.walking_ms += gap_ms;
			day.walking_distance_m += distance;
		}
	} else add_dwell(day, from.whereabouts, gap_ms);
}

double minutes(double ms) {
	return lapilli::js_math::js_round(ms / kMinuteMs);
}

//Number((m / 1000).toFixed(2))
double kilometers(double meters) {
	return portus::js_number(lapilli::js_math::js_to_fixed(meters / 1000, 2)).value_or(0);
}

Json describe(const std::string& date, const Day& day) {
	Json places = Json::array();
	double in_places = 0;
	Tally<double> place_minutes;
	for (const auto& [name, ms] : day.away_places_ms.entries()) {
		if (minutes(ms) > 0) place_minutes[name] = minutes(ms);
	}
	for (const auto& [name, spent] : place_minutes.top(place_minutes.entries().size(), std::greater<>())) {
		places.push_back(Json::object({ { "name", name }, { "minutes", spent } }));
		in_places += spent;
	}
	const double moving = minutes(day.away_moving_ms);
	const double unknown = minutes(day.away_unknown_ms);
	return Json::object({
		{ "date", date }, { "distance_km", kilometers(day.distance_m) }, { "walking_distance_km", kilometers(day.walking_distance_m) },
		{ "walking_minutes", minutes(day.walking_ms) }, { "travel_minutes", minutes(day.travel_ms) },
		{ "home_minutes", minutes(day.home_ms) }, { "away_minutes", moving + in_places + unknown }, { "away_moving_minutes", moving },
		{ "away_places", std::move(places) }, { "away_unknown_minutes", unknown },
	});
}

}

std::vector<Place> registered_places(db::Database& db) {
	std::vector<Place> places;
	db.prepare(R"sql(
		SELECT name, latitude, longitude, radius_m, is_home
		FROM work_locations
		WHERE latitude IS NOT NULL AND longitude IS NOT NULL)sql")
		.for_each([&](const auto& row) {
			const double radius = row.column_is_null(3) ? kDefaultRadiusM : row.column_double(3);
			places.push_back({ row.column_text(0), { row.column_double(1), row.column_double(2) }, radius, row.column_int64(4) == 1 });
		});
	return places;
}

std::vector<GpsFix> recent_fixes(db::Database& db, double days, std::int64_t now_ms) {
	std::vector<GpsFix> fixes;
	db.prepare(R"sql(
		SELECT recorded_at, lat, lon, accuracy_m
		FROM gps_locations
		WHERE user_id = 'me' AND date(recorded_at, 'localtime') >= ?
		ORDER BY recorded_at ASC)sql")
		.bind_all(first_day(days, now_ms)).for_each([&](const auto& row) {
			const std::optional<double> accuracy = row.column_is_null(3) ? std::nullopt : std::optional(row.column_double(3));
			fixes.push_back({ row.column_text(0), { row.column_double(1), row.column_double(2) }, accuracy });
		});
	return fixes;
}

Json gps_walking(const std::vector<GpsFix>& fixes, const std::vector<Place>& places, double days, std::int64_t now_ms) {
	std::unordered_map<std::string, Day> by_day;
	std::optional<Fix> previous;
	for (const GpsFix& recorded : fixes) {
		const std::optional<std::int64_t> time = time_of(recorded.recorded_at);
		if (!time) {
			previous.reset();
			continue;
		}
		const bool is_accurate = !recorded.accuracy_m || *recorded.accuracy_m < kMaxAccuracyM;
		Fix fix = { *time, js::local_date(*time), recorded.at, is_accurate, locate(recorded.at, places) };
		if (previous && previous->day == fix.day && fix.is_accurate && previous->is_accurate) {
			const auto gap_ms = static_cast<double>(fix.time_ms - previous->time_ms);
			if (gap_ms > 0 && gap_ms <= kMaxDwellGapMs) add_gap(by_day[fix.day], *previous, fix);
		}
		previous = std::move(fix);
	}

	Json out = Json::array();
	for (const std::string& day : day_names(days, now_ms)) out.push_back(describe(day, by_day[day]));
	return out;
}

}
