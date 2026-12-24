// Domain: home-presence-notice
#include "home_presence/settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string_view>
#include <utility>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>
#include <portus/id.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::home_presence {

using portus::Json;

namespace {

constexpr const char* kDefaultRuleName = "帰宅・出発通知";
constexpr std::size_t kMaxNameUnits = 80;
constexpr std::size_t kMaxMessageUnits = 200;

double whole_in(const Json& holder, const char* name, double fallback, double min, double max) {
	const double given = js::to_number(holder.find(name));
	return std::clamp(lapilli::js_math::js_round(std::isfinite(given) ? given : fallback), min, max);
}

std::string short_text(const Json& value, std::size_t max_units) {
	return js::slice_units(portus::ecma_trim(value.as_string()), max_units);
}

bool is_true(const Json& value) { return value.is_bool() && value.as_bool(); }
bool is_false(const Json& value) { return value.is_bool() && !value.as_bool(); }

//読めなければ null
Json parsed(const settings::Values& values, const char* key) {
	const std::string text = values.text(key);
	if (text.empty()) return {};
	try {
		return Json::parse(text);
	} catch (const portus::JsonError&) {
		return {};
	}
}

}

Config config_from(const Json& value) {
	const Config defaults;
	return {
		.is_enabled = is_true(value.at("enabled")),
		.near_radius_m = whole_in(value, "nearRadiusM", defaults.near_radius_m, 300, 5000),
		.margin_m = whole_in(value, "hysteresisM", defaults.margin_m, 0, 300),
		.stale_minutes = whole_in(value, "staleMin", defaults.stale_minutes, 1, 120),
		.cooldown_minutes = whole_in(value, "cooldownMin", defaults.cooldown_minutes, 0, 180),
	};
}

std::vector<Rule> rules_from(const Json& value) {
	std::vector<Rule> rules;
	for (const Json& given : value.items()) {
		if (!given.is_object() && !given.is_array()) continue;
		std::string id(portus::ecma_trim(given.at("id").as_string()));
		std::string name = short_text(given.at("name"), kMaxNameUnits);
		rules.push_back({
			.id = id.empty() ? portus::uuidv4() : std::move(id),
			.name = name.empty() ? kDefaultRuleName : std::move(name),
			.is_enabled = !is_false(given.at("enabled")),
			.event = event_from(given.at("event").as_string()).value_or(Event::depart),
			.message = short_text(given.at("message"), kMaxMessageUnits),
			.has_tasks = !is_false(given.at("includeTasks")),
			.filter = tasks::filter_from(given.at("filter")),
			.is_sent_when_empty = is_true(given.at("sendWhenEmpty")),
			.destinations = destinations_from(given.at("destinations")),
		});
	}
	return rules;
}

Json to_json(const Config& config) {
	return Json::object({
		{ "enabled", config.is_enabled }, { "nearRadiusM", config.near_radius_m }, { "hysteresisM", config.margin_m },
		{ "staleMin", config.stale_minutes }, { "cooldownMin", config.cooldown_minutes },
	});
}

Json to_json(const std::vector<Rule>& rules) {
	Json out = Json::array();
	for (const Rule& rule : rules) {
		out.push_back(Json::object({
			{ "id", rule.id }, { "name", rule.name }, { "enabled", rule.is_enabled }, { "event", name_of(rule.event) }, { "message", rule.message },
			{ "includeTasks", rule.has_tasks }, { "filter", tasks::to_json(rule.filter) }, { "sendWhenEmpty", rule.is_sent_when_empty }, { "destinations", to_json(rule.destinations) },
		}));
	}
	return out;
}

Json to_json(const State& state) {
	return Json::object({ { "zone", name_of(state.zone) }, { "lastEventAt", state.last_event_at } });
}

Config load_config(const settings::Values& values) {
	return config_from(parsed(values, kConfigKey));
}

std::vector<Rule> load_rules(const settings::Values& values) {
	return rules_from(parsed(values, kRulesKey));
}

std::optional<State> load_state(const settings::Values& values) {
	const Json saved = parsed(values, kStateKey);
	const std::optional<Zone> zone = zone_from(saved.at("zone").as_string());
	if (!zone) return std::nullopt;
	State state{ .zone = *zone };
	for (const Event event : kEvents) {
		if (const Json& at = saved.at("lastEventAt").at(name_of(event)); at.is_number()) state.last_event_at.set(name_of(event), at);
	}
	return state;
}

}
