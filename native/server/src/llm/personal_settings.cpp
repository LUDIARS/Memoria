// Domain: ai-hub
#include "llm/personal_settings.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <string_view>

#include "js/coerce.hpp"

namespace memoria::server::llm {

using portus::Json;

namespace {

constexpr const char* kMemo = "diary.global_memo";
constexpr const char* kDefaultActivity = "moderate";
constexpr std::string_view kActivityLevels[] = { "sedentary", "light", "moderate", "active", "very_active" };

Json number_or_null(const settings::Values& values, const char* key) {
	const std::string text = values.text(key);
	return text.empty() ? Json() : Json(js::to_number(Json(text)));
}

//null と無いものは空にし、数だけを受ける
void put_number(settings::Patch& patch, const char* key, const Json& value) {
	if (value.is_null()) patch.insert_or_assign(key, "");
	else if (value.is_number() && std::isfinite(value.as_number())) patch.insert_or_assign(key, js::to_string(value));
}

}

void add_personal_view(Json& view, const settings::Values& values) {
	const std::string activity = values.text("user.activity_level");
	view.set("diary_global_memo", values.text(kMemo));
	view.set("user_profile", Json::object({
		{ "age", number_or_null(values, "user.age") },
		{ "sex", values.text("user.sex") },
		{ "weight_kg", number_or_null(values, "user.weight_kg") },
		{ "height_cm", number_or_null(values, "user.height_cm") },
		{ "activity_level", activity.empty() ? kDefaultActivity : activity },
	}));
}

void add_personal_patch(settings::Patch& patch, const Json& body) {
	if (const Json& memo = body.at("diary_global_memo"); memo.is_string()) patch.insert_or_assign(kMemo, memo.as_string());
	const Json& profile = body.at("user_profile");
	if (!profile.is_object() && !profile.is_array()) return;
	put_number(patch, "user.age", profile.at("age"));
	put_number(patch, "user.weight_kg", profile.at("weight_kg"));
	put_number(patch, "user.height_cm", profile.at("height_cm"));
	if (const Json& sex = profile.at("sex"); sex.is_string()) {
		patch.insert_or_assign("user.sex", sex.as_string() == "male" || sex.as_string() == "female" ? sex.as_string() : "");
	}
	const std::string& activity = profile.at("activity_level").as_string();
	if (std::find(std::begin(kActivityLevels), std::end(kActivityLevels), activity) != std::end(kActivityLevels)) patch.insert_or_assign("user.activity_level", activity);
}

}
