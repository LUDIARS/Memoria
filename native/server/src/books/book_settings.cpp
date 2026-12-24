// Domain: books
#include "books/book_settings.hpp"

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "input_check/checker.hpp"
#include "js/text.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr const char* kConfigKey = "books.config";
constexpr const char* kHiddenMark = "•";

Json to_json(const Config& config) {
	return Json::object({
		{ "defaultsVersion", config.defaults_version }, { "enabled", config.is_enabled }, { "weeklyDay", config.weekly_day }, { "weeklyHour", config.weekly_hour },
		{ "watchMinRating", config.watch_min_rating }, { "maxWatchTargets", config.max_watch_targets }, { "newReleaseLookbackDays", config.lookback_days },
		{ "newReleaseLookaheadDays", config.lookahead_days }, { "suggestionCount", config.suggestion_count }, { "rakutenApplicationId", config.rakuten_application_id },
		{ "sources", Json::object({ { "googleBooks", config.sources.google_books }, { "openbd", config.sources.openbd }, { "ndl", config.sources.ndl }, { "rakuten", config.sources.rakuten } }) },
	});
}

Sources check_sources(input_check::Checker& check, const Json* written) {
	const input_check::Path path{ "sources" };
	if (!check.object(written, path)) return {};
	const auto flag = [&](const char* key) { return check.boolean(written->find(key), input_check::child(path, key)).as_bool(); };
	Sources sources;
	sources.google_books = flag("googleBooks");
	sources.openbd = flag("openbd");
	sources.ndl = flag("ndl");
	sources.rakuten = flag("rakuten");
	return sources;
}

}

Sources Config::usable_sources() const {
	Sources usable = sources;
	usable.rakuten = sources.rakuten && !portus::ecma_trim(rakuten_application_id).empty();
	return usable;
}

CheckedConfig check_config(const Json& written) {
	constexpr std::size_t kMaxIdChars = 120;
	input_check::Checker check;
	if (!check.object(&written, {})) return { {}, check.take_issues() };
	const auto number = [&](const char* key, double min, double max) {
		const double value = check.integer(written.find(key), { key }, min, max).as_number();
		return value >= min && value <= max ? static_cast<int>(value) : 0;
	};
	Config config;
	config.defaults_version = written.find("defaultsVersion") ? number("defaultsVersion", 0, kDefaultsVersion) : 0;
	config.is_enabled = check.boolean(written.find("enabled"), { "enabled" }).as_bool();
	config.weekly_day = number("weeklyDay", 0, 6);
	config.weekly_hour = number("weeklyHour", 0, 23);
	config.watch_min_rating = number("watchMinRating", 1, 5);
	config.max_watch_targets = number("maxWatchTargets", 1, 100);
	config.lookback_days = number("newReleaseLookbackDays", 1, 365);
	config.lookahead_days = number("newReleaseLookaheadDays", 0, 365);
	config.suggestion_count = number("suggestionCount", 1, 30);
	if (const Json* id = written.find("rakutenApplicationId")) config.rakuten_application_id = check.text(id, { "rakutenApplicationId" }, { .max = kMaxIdChars }).as_string();
	config.sources = check_sources(check, written.find("sources"));
	return { std::move(config), check.take_issues() };
}

Config load_config(db::Database& db) {
	const Json row = db::select_one(db, "SELECT value FROM app_settings WHERE key = ?", { kConfigKey });
	const std::string& text = row.at("value").as_string();
	if (text.empty()) return {};
	try {
		CheckedConfig checked = check_config(Json::parse(text));
		return checked.issues.items().empty() ? std::move(checked.config) : Config{};
	} catch (const portus::JsonError&) {
		return {};
	}
}

Config save_config(db::Database& db, Config config) {
	config.defaults_version = kDefaultsVersion;
	db::execute(db, "INSERT INTO app_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value", { kConfigKey, to_json(config).dump() });
	return config;
}

Json shown_config(Config config) {
	constexpr std::size_t kShownUnits = 4;
	std::string& id = config.rakuten_application_id;
	if (!id.empty()) id = "••••" + js::last_units(id, kShownUnits);
	return to_json(config);
}

Config keep_rakuten_id(const Config& current, Config incoming) {
	const std::string_view id = portus::ecma_trim(incoming.rakuten_application_id);
	if (id.empty() || id.find(kHiddenMark) != std::string_view::npos) incoming.rakuten_application_id = current.rakuten_application_id;
	return incoming;
}

}
