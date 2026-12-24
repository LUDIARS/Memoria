// Domain: location-and-presence
#include "workplaces/checkin.hpp"

#include <algorithm>
#include <cmath>

#include <lapilli/js_math.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "workplaces/match.hpp"
#include "workplaces/store.hpp"

namespace memoria::server::workplaces {

using portus::Json;

namespace {

constexpr const char* kCurrentId = "workplace.current.id";
constexpr const char* kCurrentAt = "workplace.current.at";
constexpr const char* kCurrentSource = "workplace.current.source";
constexpr double kMinRadiusM = 20;
constexpr double kMaxRadiusM = 2000;
constexpr double kDefaultRadiusM = 150;
constexpr double kEarthRadiusM = 6'371'000;		//Node 版のチェックインだけが使う値。距離を画面に出すので揃える

Json place_or_null(const Json* place) {
	return place ? *place : Json();
}

double match_radius(const settings::Values& values) {
	const double chosen = settings::privacy_view(values).at("workplace_match_radius_m").as_number();
	return std::clamp(std::isnan(chosen) || chosen == 0 ? kDefaultRadiusM : chosen, kMinRadiusM, kMaxRadiusM);
}

//いまの場所の番号。無ければ 0
double current_place(const settings::Values& values) {
	return js::to_number(Json(values.text(kCurrentId)));
}

}

Json check_in_by_position(db::Database& db, const geo::Point& at, std::int64_t now_ms) {
	const settings::Values values = settings::load(db);
	const Json places = list(db);
	const Nearest found = nearest_place(places, at, match_radius(values), kEarthRadiusM);
	const double current = current_place(values);
	const bool has_current = current != 0 && !std::isnan(current);
	const bool is_changed = found.place ? found.place->at("id") != Json(current) : has_current;
	if (is_changed) settings::save(db, { { kCurrentId, found.place ? js::to_string(found.place->at("id")) : "" }, { kCurrentAt, portus::iso_time(now_ms) } });
	return Json::object({
		{ "matched", found.place != nullptr }, { "workplace", place_or_null(found.place) },
		{ "distance_m", found.place ? Json(lapilli::js_math::js_round(found.distance_m)) : Json() },
		{ "changed", is_changed }, { "broadcast", nullptr },
	});
}

Json check_in_by_wifi(db::Database& db, const std::string& ssid, bool is_wired, std::int64_t now_ms) {
	const Json places = list(db);
	const Json* place = place_with_wifi(places, ssid);
	const bool is_by_wifi = place != nullptr;
	if (!place && is_wired) place = home_place(places);
	const bool is_changed = place && place->at("id") != Json(current_place(settings::load(db)));
	if (is_changed) {
		settings::save(db, {
			{ kCurrentId, js::to_string(place->at("id")) }, { kCurrentAt, portus::iso_time(now_ms) },
			{ kCurrentSource, is_by_wifi ? "wifi:" + ssid : "wired:home" },
		});
	}
	return Json::object({
		{ "matched", place != nullptr }, { "workplace", place_or_null(place) }, { "ssid", ssid },
		{ "source", place ? Json(is_by_wifi ? "wifi" : "wired") : Json() }, { "changed", is_changed }, { "broadcast", nullptr },
	});
}

}
