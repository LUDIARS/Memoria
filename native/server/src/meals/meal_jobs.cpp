// Domain: environment-sensing
#include "meals/meal_jobs.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <optional>
#include <utility>
#include <vector>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "meals/additions.hpp"
#include "meals/analysis.hpp"
#include "meals/input.hpp"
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

bool has_photo(const Json& meal) {
	return !meal.at("photo_path").as_string().empty();
}

const std::string& name_of(const Json& meal) {
	const std::string& corrected = meal.at("user_corrected_description").as_string();
	return corrected.empty() ? meal.at("description").as_string() : corrected;
}

Json finished() {
	return Json::object({ { "ai_status", "done" }, { "ai_error", nullptr } });
}

void estimate_whole_meal(const MealDeps& deps, double meal_id, const std::string& food_name) {
	CalorieEstimate found;
	Json result = finished();
	try {
		found = estimate_calories(deps.llm, food_name);
		if (!found.calories) result = failure("calorie estimate unavailable");
	} catch (const std::exception& error) {
		result = failure(error.what());
		deps.log.warn("[meal#" + js::to_string(Json(meal_id)) + "] calorie estimate failed: " + error.what());
	}
	deps.database.with([&](db::Database& db) {
		const Json meal = find(db, meal_id);
		if (meal.is_null()) return;
		if (found.calories) update(db, meal_id, changes_of_whole_meal(meal, found));
		if (!has_photo(meal)) update(db, meal_id, result);		//写真のある食事の状態は、写真の解析が書く
	});
}

//待つ間に前の品が消されると番号がずれるので、名前も確かめる
bool is_waiting_item(const Json& item, const std::string& food_name) {
	return item.is_object() && item.at("name") == Json(food_name) && item.at("calories").is_null();
}

void estimate_addition(const MealDeps& deps, double meal_id, std::size_t index, const std::string& food_name) {
	const CalorieEstimate found = estimate_calories(deps.llm, food_name);
	if (!found.calories) return;
	deps.database.with([&](db::Database& db) {
		std::vector<Json> additions = read_additions(find(db, meal_id)).items();
		auto item = additions.end();
		if (index < additions.size() && is_waiting_item(additions[index], food_name)) item = additions.begin() + static_cast<std::ptrdiff_t>(index);
		else item = std::ranges::find_if(additions, [&](const Json& one) { return is_waiting_item(one, food_name); });
		if (item == additions.end()) return;
		item->set("calories", *found.calories);
		update(db, meal_id, Json::object({ { "additions_json", Json(std::move(additions)).dump() } }));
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
		if (addition_index == kWholeMeal) return estimate_whole_meal(deps, meal_id, food_name);
		try {
			estimate_addition(deps, meal_id, static_cast<std::size_t>(addition_index), food_name);
		} catch (const std::exception& error) {
			deps.log.warn("[meal#" + js::to_string(Json(meal_id)) + "] calorie estimate failed: " + error.what());
		}
	});
}

void enqueue_analysis(const MealDeps& deps, const Json& meal) {
	const double id = meal.at("id").as_number();
	if (has_photo(meal) || name_of(meal).empty()) enqueue_photo_analysis(deps, id);
	else enqueue_calorie_estimate(deps, id, kWholeMeal, name_of(meal));
}

void enqueue_unanalyzed(const MealDeps& deps) {
	const auto [meals, may_estimate] = deps.database.with([](db::Database& db) {
		return std::pair(list_unanalyzed(db), is_on(db, "meals_auto_vision"));
	});
	for (const Json& meal : meals.items()) {
		const bool has_calories = !meal.at("calories").is_null() || !meal.at("user_corrected_calories").is_null();
		if (has_photo(meal) || (may_estimate && !has_calories)) enqueue_analysis(deps, meal);
		else deps.database.with([&](db::Database& db) { update(db, meal.at("id").as_number(), finished()); });
	}
}

}
