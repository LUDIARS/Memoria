// Domain: location-and-presence
#pragma once
//Google に、その場所の施設の名前と住所を聞く
#include <optional>
#include <string>

#include "config.hpp"
#include "geo/distance.hpp"
#include "place_names/recent_errors.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::place_names {

struct Place {
	std::optional<std::string> name;
	std::optional<std::string> address;
};

class GooglePlaces {
public:
	GooglePlaces(const EnvLookup& env, runtime::StopFlag stop, RecentErrors& errors);

	//20m 以内の施設 1 つ (Places API (New) の searchNearby)。無い・失敗したら nullopt
	[[nodiscard]] std::optional<Place> nearby(const geo::Point& at, const std::string& api_key) const;
	//住所だけ (Geocoding API)。無い・失敗したら nullopt
	[[nodiscard]] std::optional<std::string> address_of(const geo::Point& at, const std::string& api_key) const;

private:
	const std::string places_base_;
	const std::string geocode_base_;
	const runtime::StopFlag stop_;
	RecentErrors& errors_;
};

}
