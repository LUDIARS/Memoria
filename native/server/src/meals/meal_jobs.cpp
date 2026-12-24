// Domain: environment-sensing
#include "meals/meal_jobs.hpp"

#include <exception>
#include <filesystem>
#include <optional>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "meals/additions.hpp"
#include "meals/analysis.hpp"
#include "meals/store.hpp"

namespace memoria::server::meals {

using portus::Json;

namespace {

constexpr std::size_t kMaxError = 500;
constexpr std::size_t kTitleUnits = 40;

Json failure(std::string_view reason) {
	return Json::object({ { "ai_status", "error" }, { "ai_error", js::slice_units(reason, kMaxError) } });
}

Json analyze(const MealDeps& deps, const std::string& photo_name) {
	const std::optional<std::filesystem::path> photo = deps.photos.find(photo_name);
	if (!photo) return failure("photo file missing");
	try {
		const PhotoAnalysis found = analyze_photo(deps.llm, *photo);
		return Json::object({
			{ "description", found.description }, { "calories", found.calories }, { "items_json", found.items.dump() },
			{ "nutrients_json", found.nutrients.is_null() ? Json() : Json(found.nutrients.dump()) },
			{ "ai_status", "done" }, { "ai_error", nullptr },
		});
	} catch (const std::exception& error) {
		return failure(error.what());
	}
}

Json changes_of_whole_meal(const Json& meal, const CalorieEstimate& found) {
	Json changes = Json::object();
	if (meal.at("user_corrected_calories").is_null() && meal.at("calories").is_null()) changes.set("user_corrected_calories", *found.calories);
	if (!js::truthy(meal.at("nutrients_json")) && !found.nutrients.is_null()) changes.set("nutrients_json", found.nutrients.dump());
	return changes;
}

Json changes_of_addition(const Json& meal, std::size_t index, double calories) {
	Json additions = Json::array();
	bool is_changed = false;
	const Json before = read_additions(meal);
	for (std::size_t i = 0; i < before.items().size(); ++i) {
		Json item = before.items()[i];
		if (i == index && item.is_object() && item.at("calories").is_null()) {
			item.set("calories", calories);
			is_changed = true;
		}
		additions.push_back(std::move(item));
	}
	return is_changed ? Json::object({ { "additions_json", additions.dump() } }) : Json::object();
}

void write_estimate(const MealDeps& deps, double meal_id, int addition_index, const CalorieEstimate& found) {
	deps.database.with([&](db::Database& db) {
		const Json meal = find(db, meal_id);
		if (meal.is_null()) return;
		update(db, meal_id, addition_index == kWholeMeal ? changes_of_whole_meal(meal, found)
			: changes_of_addition(meal, static_cast<std::size_t>(addition_index), *found.calories));
	});
}

}

void enqueue_photo_analysis(const MealDeps& deps, double meal_id) {
	Json meta = Json::object({ { "kind", "meal-vision" }, { "meal_id", meal_id }, { "title", "meal #" + js::to_string(Json(meal_id)) } });
	deps.queue.enqueue(std::move(meta), [deps, meal_id] {
		const Json meal = deps.database.with([&](db::Database& db) { return find(db, meal_id); });
		if (meal.is_null()) return;
		const Json changes = analyze(deps, meal.at("photo_path").as_string());
		deps.database.with([&](db::Database& db) { update(db, meal_id, changes); });
	});
}

void enqueue_calorie_estimate(const MealDeps& deps, double meal_id, int addition_index, const std::string& food_name) {
	Json meta = Json::object({ { "kind", "meal-calorie" }, { "meal_id", meal_id }, { "title", "kcal: " + js::slice_units(food_name, kTitleUnits) } });
	deps.queue.enqueue(std::move(meta), [deps, meal_id, addition_index, food_name] {
		try {
			const CalorieEstimate found = estimate_calories(deps.llm, food_name);
			if (found.calories) write_estimate(deps, meal_id, addition_index, found);
		} catch (const std::exception& error) {
			deps.log.warn("[meal#" + js::to_string(Json(meal_id)) + "] calorie estimate failed: " + error.what());
		}
	});
}

void enqueue_unanalyzed(const MealDeps& deps) {
	for (const double id : deps.database.with(list_unanalyzed)) enqueue_photo_analysis(deps, id);
}

}
