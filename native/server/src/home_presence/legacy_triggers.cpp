// Domain: home-presence-notice
#include "home_presence/legacy_triggers.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "home_presence/settings.hpp"

namespace memoria::server::home_presence {

using portus::Json;

namespace {

constexpr const char* kTriggersKey = "features.discord.notify.triggers";
constexpr const char* kDoneKey = "features.home_presence.migrated_gps_triggers";

Json read_triggers(const settings::Values& values) {
	try {
		return Json::parse(values.text(kTriggersKey));
	} catch (const portus::JsonError&) {
		return {};		//空か、壊れている。残す形も分からないので触らない
	}
}

//今の決まりの形にする。無い項目は入れず、既定に任せる
Json as_rule(const Json& trigger) {
	const Json& channel = trigger.at("channel");
	return Json::object({
		{ "id", trigger.at("id") }, { "name", trigger.at("name") }, { "enabled", trigger.at("enabled") },
		{ "event", name_of(trigger.at("trigger").at("event").as_string() == "depart" ? Event::depart : Event::arrive) },
		{ "filter", trigger.at("filter") },
		{ "destinations", Json::array({ Json::object({ { "kind", "discord" }, { "channel", channel.is_string() ? channel : Json(kDiscordChannels.front()) } }) }) },
	});
}

}

std::size_t move_gps_triggers(db::Database& db) {
	const settings::Values values = settings::load(db);
	if (values.find(kDoneKey) == "1") return 0;
	settings::Patch patch = { { kDoneKey, "1" } };
	std::size_t moved_count = 0;
	if (const Json triggers = read_triggers(values); triggers.is_array()) {
		Json moving = Json::array();
		Json staying = Json::array();
		for (const Json& trigger : triggers.items()) {
			if (trigger.at("trigger").at("type").as_string() == "gps") moving.push_back(as_rule(trigger));
			else staying.push_back(trigger);
		}
		std::vector<Rule> moved = rules_from(moving);
		moved_count = moved.size();
		if (!moved.empty()) {
			//前から動いていたなら、こちらの判定も入れて引き継ぐ
			if (std::ranges::any_of(moved, &Rule::is_enabled)) {
				Config config = load_config(values);
				config.is_enabled = true;
				patch[kConfigKey] = to_json(config).dump();
			}
			std::vector<Rule> rules = load_rules(values);
			const std::vector<Rule> known = rules;
			std::ranges::copy_if(std::move(moved), std::back_inserter(rules), [&](const Rule& rule) { return std::ranges::find(known, rule.id, &Rule::id) == known.end(); });
			patch[kRulesKey] = to_json(rules).dump();
		}
		patch[kTriggersKey] = staying.dump();
	}
	settings::save(db, patch);
	return moved_count;
}

}
