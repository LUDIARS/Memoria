// Domain: spending-log
#include "spending_log/stay_match.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include <lapilli/js_math.hpp>

#include "db/json_row.hpp"
#include "geo/distance.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::spending_log {

using portus::Json;

namespace {

constexpr double kWindowMs = 30 * 60 * 1000;		//支払いの前後
constexpr double kSamePlaceM = 300;				//店の大きさと GPS の誤差から
constexpr double kElsewhereM = 2000;			//ここまで離れていれば、同じ時刻に別の場所にいた
constexpr double kEarthRadiusM = 6'371'000;
constexpr const char* kUserId = "me";

double time_of(const Json& written) {
	const std::optional<std::int64_t> time = js::parse_date(written.as_string());
	return time ? static_cast<double>(*time) : std::numeric_limits<double>::quiet_NaN();
}

const Json& nearest_in_time(const Json& points, double anchor) {
	const Json* best = &points.items().front();
	for (const Json& point : points.items()) {
		if (std::fabs(time_of(point.at("recorded_at")) - anchor) < std::fabs(time_of(best->at("recorded_at")) - anchor)) best = &point;
	}
	return *best;
}

struct Match {
	const char* status = "no_gps";
	Json nearest;
	Json distance_m;
	Json enriched_name;		//GPS の側に名前が無く、店の名前で補えるとき
};

Json gps_view(const Json& point) {
	return Json::object({ { "recorded_at", point.at("recorded_at") }, { "place_name", point.at("place_name") } });
}

class StayMatcher {
public:
	explicit StayMatcher(db::Database& db) : db_(db) {}

	Match match(const Json& record) {
		const Json& anchor = record.at("occurred_at");
		const Json points = anchor.is_null() ? points_of_day(record.at("date").as_string()) : points_around(time_of(anchor));
		if (points.items().empty()) return {};
		const Json& name = record.at("place").at("name");
		const Json& location = record.at("place").at("location");
		if (!location.is_null()) return match_by_distance(points, location, name);
		const Json& nearest = anchor.is_null() ? points.items().front() : nearest_in_time(points, time_of(anchor));
		return { "time_matched", gps_view(nearest), {}, js::truthy(nearest.at("place_name")) ? Json() : name };
	}

private:
	static Match match_by_distance(const Json& points, const Json& location, const Json& name) {
		const geo::Point spent_at{ location.at("latitude").as_number(), location.at("longitude").as_number() };
		const Json* best = nullptr;
		double best_distance = std::numeric_limits<double>::infinity();
		for (const Json& point : points.items()) {
			const double distance = geo::meters_between(spent_at, { point.at("lat").as_number(), point.at("lon").as_number() }, kEarthRadiusM);
			if (best && !(distance < best_distance)) continue;
			best = &point;
			best_distance = distance;
		}
		const bool is_same_place = best_distance <= kSamePlaceM;
		const char* const status = is_same_place ? "confirmed_by_gps" : best_distance >= kElsewhereM ? "conflict" : "time_matched";
		return { status, gps_view(*best), lapilli::js_math::js_round(best_distance), is_same_place && !js::truthy(best->at("place_name")) ? name : Json() };
	}

	Json points_around(double anchor) {
		return db::select_all(db_, R"sql(SELECT recorded_at, lat, lon, place_name FROM gps_locations
     WHERE user_id = ? AND recorded_at >= ? AND recorded_at <= ? ORDER BY recorded_at ASC)sql", { kUserId, js::iso_string(anchor - kWindowMs), js::iso_string(anchor + kWindowMs) });
	}
	//索引の使えない検索なので、同じ日は 1 度だけ引く
	const Json& points_of_day(const std::string& date) {
		const auto found = days_.find(date);
		if (found != days_.end()) return found->second;
		return days_.emplace(date, db::select_all(db_, R"sql(SELECT recorded_at, lat, lon, place_name FROM gps_locations
     WHERE user_id = ? AND date(recorded_at, 'localtime') = ? ORDER BY recorded_at ASC)sql", { kUserId, date })).first->second;
	}

	db::Database& db_;
	std::map<std::string, Json> days_;
};

Json evidence_view(const Json& record, Match match) {
	return Json::object({
		{ "record_id", record.at("id") }, { "date", record.at("date") }, { "occurred_at", record.at("occurred_at") }, { "source_kind", record.at("source_kind") },
		{ "amount", record.at("amount") }, { "currency", record.at("currency") }, { "place_name", record.at("place").at("name") },
		{ "google_maps_url", record.at("place").at("google_maps_url") },
		{ "status", match.status }, { "nearest_gps", std::move(match.nearest) }, { "distance_m", std::move(match.distance_m) }, { "enriched_place_name", std::move(match.enriched_name) },
	});
}

struct Day {
	std::vector<Json> entries;
	int confirmed_count = 0;
	int conflict_count = 0;
};

}

StayDays match_stays(db::Database& db, const Json& records) {
	std::map<std::string, Day, std::greater<>> days;
	StayMatcher matcher(db);
	for (const Json& record : records.items()) {
		Match match = matcher.match(record);
		const std::string_view status = match.status;
		Day& day = days[record.at("date").as_string()];
		if (status == "confirmed_by_gps") ++day.confirmed_count;
		if (status == "conflict") ++day.conflict_count;
		day.entries.push_back(evidence_view(record, std::move(match)));
	}
	StayDays out{ .days = Json::array(), .count = records.items().size() };
	for (auto& [date, day] : days) {
		std::ranges::stable_sort(day.entries, {}, [](const Json& entry) -> const std::string& { return entry.at("occurred_at").as_string(); });
		out.days.push_back(Json::object({ { "date", date }, { "entries", Json(std::move(day.entries)) }, { "confirmed_count", day.confirmed_count }, { "conflict_count", day.conflict_count } }));
	}
	return out;
}

}
