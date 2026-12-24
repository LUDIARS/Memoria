// Domain: feed-ingestion
#include "rss/feed_settings.hpp"

#include <cmath>
#include <optional>
#include <string>

#include "js/coerce.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

bool flag(const settings::Values& values, const char* key, bool fallback) {
	const std::optional<std::string> value = values.find(key);
	return value ? *value == "1" || *value == "true" : fallback;
}

double number(const settings::Values& values, const char* key, double fallback) {
	const double value = values.number(key, fallback);
	return std::isfinite(value) ? value : fallback;
}

}

Json FeedSettings::to_json() const {
	return Json::object({
		{ "enabled", is_enabled }, { "poll_interval_minutes", interval_minutes }, { "auto_score", auto_score },
		{ "min_score_notify", min_score_to_notify }, { "notify_enabled", notify_enabled }, { "auto_summarize", auto_summarize },
	});
}

FeedSettings feed_settings(db::Database& db) {
	const settings::Values values = settings::load(db);
	const FeedSettings defaults;
	return {
		.is_enabled = flag(values, "rss.enabled", defaults.is_enabled),
		.interval_minutes = number(values, "rss.poll_interval_minutes", defaults.interval_minutes),
		.auto_score = flag(values, "rss.auto_score", defaults.auto_score),
		.min_score_to_notify = number(values, "rss.min_score_notify", defaults.min_score_to_notify),
		.notify_enabled = flag(values, "rss.notify_enabled", defaults.notify_enabled),
		.auto_summarize = flag(values, "rss.auto_summarize", defaults.auto_summarize),
	};
}

settings::Patch read_settings_patch(const Json& body) {
	settings::Patch patch;
	for (const char* name : { "enabled", "auto_score", "notify_enabled", "auto_summarize" }) {
		if (body.at(name).is_bool()) patch.emplace(std::string("rss.") + name, body.at(name).as_bool() ? "1" : "0");
	}
	if (const double minutes = js::to_number(body.find("poll_interval_minutes")); std::isfinite(minutes)) {
		patch.emplace("rss.poll_interval_minutes", js::to_string(Json(std::fmax(kMinIntervalMinutes, std::floor(minutes + 0.5)))));
	}
	if (const double score = js::to_number(body.find("min_score_notify")); std::isfinite(score)) {
		patch.emplace("rss.min_score_notify", js::to_string(Json(std::fmin(1, std::fmax(0, score)))));
	}
	return patch;
}

}
