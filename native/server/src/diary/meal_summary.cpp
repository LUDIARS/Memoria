// Domain: memo-and-diary
#include "diary/meal_summary.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

#include <lapilli/js_math.hpp>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "diary/values.hpp"
#include "js/coerce.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::array<const char*, 6> kNutrients = { "protein_g", "fat_g", "carbs_g", "fiber_g", "sugar_g", "sodium_mg" };
constexpr double kProteinKcal = 4;		//1 g あたり
constexpr double kFatKcal = 9;
constexpr double kCarbsKcal = 4;

//分からない (数でない) ものは 0 として足す
double known_number(const Json& value) {
	const double number = value.as_number();
	return std::isfinite(number) ? number : 0;
}

struct Additions {
	Json items = Json::array();
	double calories = 0;
};

//あとから足した品 (additions_json)。名前のあるものだけ
Additions read_additions(const Json& text) {
	Additions additions;
	const Json parsed = db::parsed_or_null(text);
	for (const Json& item : parsed.items()) {
		if (!item.at("name").is_string()) continue;
		const Json& calories = item.at("calories");
		additions.calories += known_number(calories);
		additions.items.push_back(Json::object({
			{ "name", item.at("name") }, { "calories", calories.is_number() ? calories : Json() }, { "added_at", or_null(item.at("added_at")) },
		}));
	}
	return additions;
}

Json read_nutrients(const Json& text) {
	Json parsed = db::parsed_or_null(text);
	return parsed.is_object() || parsed.is_array() ? parsed : Json();
}

//手で直した値があれば、そちら
Json base_calories(const Json& meal) {
	for (const char* column : { "user_corrected_calories", "calories" }) {
		if (meal.at(column).is_number()) return meal.at(column);
	}
	return {};
}

Json describe_meal(const Json& meal) {
	Additions additions = read_additions(meal.at("additions_json"));
	const Json base = base_calories(meal);
	const bool is_unknown = base.is_null() && additions.items.items().empty();
	const Json& corrected = meal.at("user_corrected_description");
	return Json::object({
		{ "id", meal.at("id") }, { "eaten_at", meal.at("eaten_at") }, { "description", js::truthy(corrected) ? corrected : or_null(meal.at("description")) },
		{ "base_calories", base }, { "addition_calories", additions.calories },
		{ "total_calories", is_unknown ? Json() : Json(base.as_number() + additions.calories) },
		{ "nutrients", read_nutrients(meal.at("nutrients_json")) }, { "additions", std::move(additions.items) },
		{ "location_label", or_null(meal.at("location_label")) }, { "ai_status", meal.at("ai_status") }, { "user_note", or_null(meal.at("user_note")) },
	});
}

//三大栄養素の、カロリーでの割合
Json pfc_label(const std::array<double, kNutrients.size()>& sums) {
	using lapilli::js_math::js_round;
	const double protein = sums[0] * kProteinKcal;
	const double fat = sums[1] * kFatKcal;
	const double total = protein + fat + sums[2] * kCarbsKcal;
	if (!(total > 0)) return {};
	const double protein_percent = js_round(protein / total * 100);
	const double fat_percent = js_round(fat / total * 100);
	const auto text = [](double percent) { return js::to_string(Json(percent)); };
	return "P:" + text(protein_percent) + "% / F:" + text(fat_percent) + "% / C:" + text(100 - protein_percent - fat_percent) + "%";
}

}

MealSummary summarize_meals(db::Database& db, const std::string& date) {
	const Json rows = db::select_all(db, R"sql(
		SELECT id, eaten_at, description, calories, user_corrected_description, user_corrected_calories,
		       additions_json, nutrients_json, location_label, ai_status, user_note
		FROM meals
		WHERE date(eaten_at, 'localtime') = ?
		ORDER BY eaten_at ASC)sql", { date });
	MealSummary summary{ .meals = Json::array(), .total_calories = {}, .nutrients = {}, .pfc_label = {} };
	double calories = 0;
	std::array<double, kNutrients.size()> sums{};
	bool has_nutrients = false;
	for (const Json& row : rows.items()) {
		Json meal = describe_meal(row);
		calories += meal.at("total_calories").as_number();
		const Json& nutrients = meal.at("nutrients");
		if (!nutrients.is_null()) {
			has_nutrients = true;
			for (std::size_t at = 0; at < kNutrients.size(); ++at) sums[at] += known_number(nutrients.at(kNutrients[at]));
		}
		summary.meals.push_back(std::move(meal));
	}
	if (!rows.items().empty()) summary.total_calories = calories;
	if (has_nutrients) {
		summary.nutrients = Json::object();
		for (std::size_t at = 0; at < kNutrients.size(); ++at) summary.nutrients.set(kNutrients[at], sums[at]);
		summary.pfc_label = pfc_label(sums);
	}
	return summary;
}

}
