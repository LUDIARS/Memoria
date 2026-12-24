// Domain: memo-and-diary
#include "diary/calorie_balance.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

#include "js/lower_case.hpp"
#include "js/parse_float.hpp"

namespace memoria::server::diary {

using lapilli::js_math::js_round;
using portus::Json;

namespace {

constexpr std::string_view kDefaultActivity = "moderate";
constexpr double kModerateFactor = 1.55;
constexpr std::array<std::pair<std::string_view, double>, 5> kActivityFactors = { {
	{ "sedentary", 1.2 }, { "light", 1.375 }, { kDefaultActivity, kModerateFactor }, { "active", 1.725 }, { "very_active", 1.9 },
} };
constexpr double kWalkingKcalPerKgKm = 0.6;

struct Profile {
	double age = 0;
	std::string sex;		//"male" か "female"
	double weight_kg = 0;
	double height_cm = 0;
	std::string activity_level;
};

std::string cleaned(const std::string& text) {
	return js::to_lower_case(portus::ecma_trim(text));
}

std::optional<Profile> read_profile(const settings::Values& values) {
	const auto number = [&](const char* key) { return js::parse_float(values.text(key)).value_or(std::numeric_limits<double>::quiet_NaN()); };
	std::string activity = values.text("user.activity_level");
	if (activity.empty()) activity = kDefaultActivity;
	Profile profile{
		.age = number("user.age"), .sex = cleaned(values.text("user.sex")), .weight_kg = number("user.weight_kg"),
		.height_cm = number("user.height_cm"), .activity_level = cleaned(activity),
	};
	const bool has_numbers = std::isfinite(profile.age) && std::isfinite(profile.weight_kg) && std::isfinite(profile.height_cm);
	if (!has_numbers || (profile.sex != "male" && profile.sex != "female")) return std::nullopt;
	return profile;
}

//Mifflin-St Jeor の式
double basal_metabolism(const Profile& profile) {
	const double base = 10 * profile.weight_kg + 6.25 * profile.height_cm - 5 * profile.age;
	return profile.sex == "male" ? base + 5 : base - 161;
}

double activity_factor(const std::string& level) {
	for (const auto& [name, factor] : kActivityFactors) {
		if (name == level) return factor;
	}
	return kModerateFactor;
}

}

Json calorie_balance(const settings::Values& values, std::optional<double> intake, double walked_m) {
	const std::optional<Profile> profile = read_profile(values);
	if (!profile) return {};
	if (intake && !std::isfinite(*intake)) intake.reset();
	const double basal = js_round(basal_metabolism(*profile));
	const double target = js_round(basal * activity_factor(profile->activity_level));
	const double walking = js_round(walked_m / 1000 * profile->weight_kg * kWalkingKcalPerKgKm);
	const double spent = basal + walking;
	return Json::object({
		{ "profile", Json::object({
			{ "age", profile->age }, { "sex", profile->sex }, { "weight_kg", profile->weight_kg }, { "height_cm", profile->height_cm }, { "activity_level", profile->activity_level },
		}) },
		{ "bmr", basal }, { "tdee", target }, { "walking_kcal", walking }, { "intake", intake ? Json(*intake) : Json() }, { "expenditure_total", spent },
		{ "diff_vs_target", intake ? Json(*intake - target) : Json() }, { "diff_vs_expenditure", intake ? Json(*intake - spent) : Json() },
	});
}

}
