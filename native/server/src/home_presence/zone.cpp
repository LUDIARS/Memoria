// Domain: home-presence-notice
#include "home_presence/zone.hpp"

#include <algorithm>
#include <stdexcept>

namespace memoria::server::home_presence {

using portus::Json;

const char* name_of(Zone zone) {
	switch (zone) {
	case Zone::home: return "home";
	case Zone::nearby: return "near";
	case Zone::away: return "away";
	}
	throw std::logic_error("unknown zone");
}

const char* name_of(Event event) {
	switch (event) {
	case Event::approach: return "approach";
	case Event::arrive: return "arrive";
	case Event::depart: return "depart";
	}
	throw std::logic_error("unknown presence event");
}

std::optional<Zone> zone_from(std::string_view name) {
	const auto found = std::ranges::find_if(kZones, [&](Zone zone) { return name == name_of(zone); });
	return found == kZones.end() ? std::nullopt : std::optional(*found);
}

std::optional<Event> event_from(std::string_view name) {
	const auto found = std::ranges::find_if(kEvents, [&](Event event) { return name == name_of(event); });
	return found == kEvents.end() ? std::nullopt : std::optional(*found);
}

Zone classify(double distance_m, std::optional<Zone> previous, const Radii& radii) {
	const double home_m = radii.home_m + (previous == Zone::home ? radii.margin_m : 0);
	const double near_m = std::max(radii.near_m, radii.home_m) + (previous == Zone::home || previous == Zone::nearby ? radii.margin_m : 0);
	if (distance_m <= home_m) return Zone::home;
	return distance_m <= near_m ? Zone::nearby : Zone::away;
}

std::optional<Event> event_between(Zone previous, Zone next) {
	if (previous == next) return std::nullopt;
	if (next == Zone::home) return Event::arrive;
	if (previous == Zone::home) return Event::depart;
	return next == Zone::nearby ? std::optional(Event::approach) : std::nullopt;
}

Detection detect(const std::optional<State>& previous, Zone zone, std::int64_t now_ms, double cooldown_ms) {
	if (!previous) return { std::nullopt, { .zone = zone } };
	Detection result{ event_between(previous->zone, zone), { zone, previous->last_event_at } };
	if (!result.event) return result;
	const Json* last = previous->last_event_at.find(name_of(*result.event));
	if (last && static_cast<double>(now_ms) - last->as_number() < cooldown_ms) result.event.reset();
	else result.next.last_event_at.set(name_of(*result.event), now_ms);
	return result;
}

}
