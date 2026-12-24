// Domain: activity-tracking
#include "activity/sampling_settings.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include <portus/text.hpp>

#include "http/request.hpp"
#include "settings/privacy.hpp"

namespace memoria::server::activity {

using portus::Json;

namespace {

constexpr const char* kAppSeconds = "activity.app_sample_sec";
constexpr const char* kSteamMinutes = "activity.steam_interval_min";
constexpr const char* kSteamKey = "steam.web_api_key";
constexpr const char* kSteamId = "steam.steam_id";
constexpr const char* kAppFlag = "activity_app_sampling_enabled";
constexpr const char* kSteamFlag = "activity_steam_enabled";

constexpr double kDefaultAppSeconds = 30;
constexpr double kDefaultSteamMinutes = 60;
constexpr double kMinInterval = 5;				//秒と分のどちらにも使う
constexpr double kMaxAppSeconds = 600;
constexpr double kMaxSteamMinutes = 24 * 60;

std::string trimmed(const std::string& text) {
	return std::string(portus::ecma_trim(text));
}

double app_seconds(const settings::Values& values) {
	return values.number(kAppSeconds, kDefaultAppSeconds);
}

double steam_minutes(const settings::Values& values) {
	return values.number(kSteamMinutes, kDefaultSteamMinutes);
}

//数でなければ、いちばん短い間隔にする
int interval(double value, double max) {
	return static_cast<int>(std::isfinite(value) ? std::clamp(value, kMinInterval, max) : kMinInterval);
}

}

Json sampling_view(const settings::Values& values) {
	return Json::object({
		{ "app_sampling", settings::feature_enabled(values, kAppFlag) },
		{ "steam_enabled", settings::feature_enabled(values, kSteamFlag) },
		{ "app_sample_sec", app_seconds(values) },
		{ "steam_interval_min", steam_minutes(values) },
		{ "steam_api_key_set", !trimmed(values.text(kSteamKey)).empty() },
		{ "steam_id", trimmed(values.text(kSteamId)) },
	});
}

settings::Patch sampling_patch(const Json& body) {
	settings::Patch patch;
	const auto flag = [&](const char* field, const char* key) {
		if (body.at(field).is_bool()) patch[key] = body.at(field).as_bool() ? "1" : "0";
	};
	const auto number = [&](const char* field, const char* key, double max) {
		const Json& value = body.at(field);
		if (value.is_number() && std::isfinite(value.as_number())) patch[key] = std::to_string(interval(std::floor(value.as_number()), max));
	};
	const auto text = [&](const char* field, const char* key) {
		if (body.at(field).is_string()) patch[key] = trimmed(body.at(field).as_string());
	};
	flag("app_sampling", "features.activity.app_sampling.enabled");
	flag("steam_enabled", "features.activity.steam.enabled");
	number("app_sample_sec", kAppSeconds, kMaxAppSeconds);
	number("steam_interval_min", kSteamMinutes, kMaxSteamMinutes);
	text("steam_api_key", kSteamKey);
	text("steam_id", kSteamId);
	return patch;
}

SamplingPlan sampling_plan(const settings::Values& values) {
	SamplingPlan plan;
	if (settings::feature_enabled(values, kAppFlag)) plan.app = std::chrono::seconds(interval(app_seconds(values), kMaxAppSeconds));
	if (settings::feature_enabled(values, kSteamFlag)) plan.steam = std::chrono::minutes(interval(steam_minutes(values), kMaxSteamMinutes));
	return plan;
}

double manual_sample_seconds(const settings::Values& values) {
	return http::js_max(kMinInterval, app_seconds(values));
}

}
