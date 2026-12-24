// Domain: location-and-presence
#include "workplaces/match.hpp"

#include <algorithm>
#include <string>

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::workplaces {

using portus::Json;

namespace {

bool lists_wifi(const Json& place, std::string_view lower_ssid) {
	const std::vector<std::string> names = portus::split(portus::to_lower(place.at("wifi_ssids").as_string()), ',');
	return std::ranges::any_of(names, [&](const std::string& name) {
		const std::string_view known = portus::ecma_trim(name);
		return !known.empty() && known == lower_ssid;
	});
}

const Json* pointer_to(const Json::Array& places, Json::Array::const_iterator found) {
	return found == places.end() ? nullptr : &*found;
}

}

Nearest nearest_place(const Json& places, const geo::Point& at, double default_radius_m, double earth_radius_m) {
	Nearest best;
	for (const Json& place : places.items()) {
		if (!place.at("latitude").is_number() || !place.at("longitude").is_number()) continue;
		const double own_radius = place.at("radius_m").as_number();
		const double distance = geo::meters_between(at, { place.at("latitude").as_number(), place.at("longitude").as_number() }, earth_radius_m);
		if (distance > (own_radius > 0 ? own_radius : default_radius_m)) continue;
		if (!best.place || distance < best.distance_m) best = { &place, distance };
	}
	return best;
}

const Json* place_with_wifi(const Json& places, std::string_view ssid) {
	const std::string lower = portus::to_lower(ssid);
	return pointer_to(places.items(), std::ranges::find_if(places.items(), [&](const Json& place) { return lists_wifi(place, lower); }));
}

const Json* home_place(const Json& places) {
	return pointer_to(places.items(), std::ranges::find_if(places.items(), [](const Json& place) { return place.at("is_home") == Json(1); }));
}

}
