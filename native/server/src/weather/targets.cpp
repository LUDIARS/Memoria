// Domain: environment-sensing
#include "weather/targets.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "blackbox/decisions.hpp"
#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "settings/store.hpp"
#include "weather/ensemble_runs.hpp"
#include "weather/place_judgement.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

constexpr double kDefaultRadiusM = 200;
constexpr double kEarthRadiusM = 6'371'000;
constexpr std::int64_t kHistoryMs = 90LL * 24 * 60 * 60 * 1000;

struct RegisteredPlace {
	std::string name;
	geo::Point at;
	bool is_home = false;
	double radius_m = kDefaultRadiusM;
};

struct PastFix {
	geo::Point at;
	std::string recorded_at;
};

std::vector<RegisteredPlace> registered_places(db::Database& db) {
	const double configured = settings::load(db).number("workplace_match_radius_m", 0);
	const double default_radius = std::isnan(configured) || configured == 0 ? kDefaultRadiusM : configured;
	std::vector<RegisteredPlace> places;
	const Json rows = db::select_all(db, "SELECT name, latitude, longitude, is_home, radius_m FROM work_locations WHERE latitude IS NOT NULL AND longitude IS NOT NULL");
	for (const Json& row : rows.items()) {
		const double radius = row.at("radius_m").as_number();
		places.push_back({ row.at("name").as_string(), { row.at("latitude").as_number(), row.at("longitude").as_number() }, row.at("is_home") == Json(1), radius > 0 ? radius : default_radius });
	}
	return places;
}

std::vector<PastFix> past_fixes(db::Database& db, std::int64_t since_ms) {
	std::vector<PastFix> fixes;
	auto rows = db.prepare("SELECT lat, lon, recorded_at FROM gps_locations WHERE recorded_at >= ?");
	rows.bind_all(js::iso_string(static_cast<double>(since_ms))).for_each([&](const auto& row) {
		fixes.push_back({ { row.column_double(0), row.column_double(1) }, row.column_text(2) });
	});
	return fixes;
}

//その曜日の位置の記録を、先に並んだ場所から順に当てはめて数える。同じ名前の場所は合わせて数える
std::map<std::string, std::int64_t> count_visits(const std::vector<PastFix>& fixes, const std::vector<RegisteredPlace>& places, int weekday) {
	std::map<std::string, std::int64_t> visits;
	for (const PastFix& fix : fixes) {
		const std::optional<std::int64_t> recorded_at = js::parse_date(fix.recorded_at);
		if (!recorded_at || js::local_time(*recorded_at).weekday != weekday) continue;
		const auto found = std::ranges::find_if(places, [&](const RegisteredPlace& place) { return geo::meters_between(fix.at, place.at, kEarthRadiusM) <= place.radius_m; });
		if (found != places.end()) ++visits[found->name];
	}
	return visits;
}

std::vector<Target> find_targets(const WeatherDeps& deps, std::int64_t now_ms) {
	std::vector<RegisteredPlace> places = deps.database.with(registered_places);
	std::vector<Target> targets;
	if (const auto home = std::ranges::find_if(places, &RegisteredPlace::is_home); home != places.end()) targets.push_back({ .name = home->name, .at = home->at, .is_home = true });
	std::erase_if(places, [](const RegisteredPlace& place) { return place.is_home; });
	if (places.empty()) return targets;

	const int weekday = js::local_time(now_ms).weekday;
	const std::vector<PastFix> fixes = deps.database.with([&](db::Database& db) { return past_fixes(db, now_ms - kHistoryMs); });
	const std::map<std::string, std::int64_t> visits = count_visits(fixes, places, weekday);
	std::vector<VisitedPlace> candidates;
	for (const RegisteredPlace& place : places) {
		const auto counted = visits.find(place.name);
		candidates.push_back({ place.name, place.at, counted == visits.end() ? 0 : counted->second });
	}

	const PlacesVerdict verdict = judge_likely_places(deps, weekday, candidates);
	for (const std::string& name : verdict.names) {
		const auto place = std::ranges::find(places, name, &RegisteredPlace::name);
		if (place == places.end() || std::ranges::find(targets, name, &Target::name) != targets.end()) continue;
		targets.push_back({ .name = name, .at = place->at, .is_home = false, .is_by_rule = verdict.is_by_rule, .rationale = verdict.rationale });
	}
	return targets;
}

}

std::vector<Target> resolve_targets(const WeatherDeps& deps, std::int64_t now_ms, chains::Step& step) {
	return step.run({ .name = "places", .failure = "judgement-failed", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) {
		WeatherDeps stoppable = deps;
		stoppable.stop = unit.stop();
		std::vector<Target> targets = find_targets(stoppable, now_ms);
		if (targets.size() > kMostTargets) targets.resize(kMostTargets);
		unit.result(Json::object({ { "targets", without_decimals(to_json(targets)) } }));
		return targets;
	});
}

const char* kind_text(const Target& target) {
	return target.is_home ? "home" : "likely";
}

Json to_json(const std::vector<Target>& targets) {
	Json out = Json::array();
	for (const Target& target : targets) {
		Json item = Json::object({ { "name", target.name }, { "lat", target.at.latitude }, { "lon", target.at.longitude }, { "kind", kind_text(target) } });
		if (!target.is_home) {
			item.set("source", blackbox::source_text(target.is_by_rule));
			item.set("rationale", target.rationale);
		}
		out.push_back(std::move(item));
	}
	return out;
}

}
