// Domain: http-api
#include "settings/privacy.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <string>

#include <portus/text.hpp>

#include "js/coerce.hpp"

namespace memoria::server::settings {

using portus::Json;

namespace {

enum class Kind { flag, text, number };

struct Field {
	const char* name;		//API での名前
	const char* key;		//app_settings での名前
	Kind kind;
	double fallback;		//flag は 0 / 1
	//PATCH で変えられるか。変えられない 3 つ (天気・性格の共有) には、それぞれの専用の経路がある
	bool can_patch = true;
	//number を PATCH で受けるときの範囲
	double min = 0;
	double max = 0;
	bool is_integer = true;
};

//並びは応答のキーの順
constexpr Field kFields[] = {
	{ "tracks_enabled", "features.tracks.enabled", Kind::flag, 1 },
	{ "tracks_visible", "features.tracks.visible", Kind::flag, 1 },
	{ "meals_enabled", "features.meals.enabled", Kind::flag, 1 },
	{ "meals_visible", "features.meals.visible", Kind::flag, 1 },
	{ "tasks_actio_share_enabled", "features.tasks.actio_share.enabled", Kind::flag, 1 },
	{ "actio_share_url", "actio.share_url", Kind::text, 0 },
	{ "tasks_reminder_enabled", "features.tasks.reminder.enabled", Kind::flag, 1 },
	{ "tasks_reminder_hour", "features.tasks.reminder.hour", Kind::number, 6, true, 0, 23 },
	{ "tasks_reminder_minute", "features.tasks.reminder.minute", Kind::number, 0, true, 0, 59 },
	{ "tasks_reminder_nuntius_enabled", "features.tasks.reminder.nuntius_enabled", Kind::flag, 0 },
	{ "tasks_reminder_nuntius_url", "features.tasks.reminder.nuntius_url", Kind::text, 0 },
	{ "mcp_autostart_enabled", "features.mcp.autostart.enabled", Kind::flag, 0 },
	{ "workplace_geo_enabled", "features.workplace.geo.enabled", Kind::flag, 1 },
	{ "workplace_auto_share_enabled", "features.workplace.share.enabled", Kind::flag, 0 },
	{ "workplace_match_radius_m", "features.workplace.match.radius_m", Kind::number, 50, true, 20, 2000 },
	//これより速い点は移動中と見なし、作業場所に数えない。0 で判定なし
	{ "workplace_max_speed_kmh", "features.workplace.max_speed_kmh", Kind::number, 5, true, 0, 200, false },
	{ "bookmarks_auto_summarize", "features.bookmarks.auto_summarize", Kind::flag, 1 },
	{ "page_metadata_auto_fetch", "features.page_metadata.auto_fetch", Kind::flag, 1 },
	{ "domain_catalog_auto_classify", "features.domain_catalog.auto_classify", Kind::flag, 1 },
	{ "meals_auto_vision", "features.meals.auto_vision", Kind::flag, 1 },
	{ "diary_auto_generate", "features.diary.auto_generate", Kind::flag, 1 },
	{ "activity_app_sampling_enabled", "features.activity.app_sampling.enabled", Kind::flag, 0 },
	{ "activity_steam_enabled", "features.activity.steam.enabled", Kind::flag, 0 },
	{ "weather_enabled", "features.weather.enabled", Kind::flag, 1, false },
	{ "weather_rain_alert_enabled", "features.weather.rain_alert.enabled", Kind::flag, 1, false },
	{ "external_share_voluptas_personality_enabled", "features.external_share.voluptas_personality.enabled", Kind::flag, 0, false },
};

Json read(const Values& values, const Field& field) {
	switch (field.kind) {
	case Kind::flag: return Json(values.flag(field.key, field.fallback != 0));
	case Kind::text: return Json(values.text(field.key));
	case Kind::number: return Json(values.number(field.key, field.fallback));
	}
	return Json();
}

//受け付けない型なら nullopt
std::optional<std::string> accept(const Field& field, const Json& value) {
	if (field.kind == Kind::flag && value.is_bool()) return value.as_bool() ? "1" : "0";
	if (field.kind == Kind::text && value.is_string()) return std::string(portus::ecma_trim(value.as_string()));
	if (field.kind == Kind::number && value.is_number()) {
		const double number = field.is_integer ? std::floor(value.as_number()) : value.as_number();
		return js::to_string(Json(std::clamp(number, field.min, field.max)));
	}
	return std::nullopt;
}

}

Json privacy_view(const Values& values) {
	Json out = Json::object();
	for (const Field& field : kFields) out.set(field.name, read(values, field));
	return out;
}

Patch privacy_patch(const Json& body) {
	Patch patch;
	for (const Field& field : kFields) {
		if (!field.can_patch) continue;
		if (auto value = accept(field, body.at(field.name))) patch.insert_or_assign(field.key, std::move(value));
	}
	return patch;
}

bool feature_enabled(const Values& values, std::string_view name) {
	const auto* found = std::find_if(std::begin(kFields), std::end(kFields), [&](const Field& field) { return field.name == name && field.kind == Kind::flag; });
	if (found == std::end(kFields)) throw std::invalid_argument("unknown feature flag: " + std::string(name));
	return values.flag(found->key, found->fallback != 0);
}

}
