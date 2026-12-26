// Domain: environment-sensing
#include "meals/meal_jobs.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <optional>
#include <utility>
#include <vector>

#include "chains/number_text.hpp"
#include "jobs/queue_turn.hpp"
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
constexpr const char* kLlmFailed = "llm-failed";

Json failure(std::string_view reason) {
	return Json::object({ { "ai_status", "error" }, { "ai_error", js::slice_units(reason, kMaxError) } });
}

Json finished() {
	return Json::object({ { "ai_status", "done" }, { "ai_error", nullptr } });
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

Json row_of(const MealDeps& deps, double id) {
	return deps.database.with([&](db::Database& db) { return find(db, id); });
}

Json nutrients_in_envelope(const Json& nutrients) {
	return chains::numbers_as_text(nutrients, { "protein_g", "fat_g", "carbs_g", "fiber_g", "sugar_g", "sodium_mg" });
}

chains::Failure meal_is_gone() {
	return { "not-found", false, "the meal is gone" };
}

//失敗は、行に理由を残してから投げる
void analyze_the_photo(const MealDeps& deps, double id, chains::Step& unit) {
	const Json meal = row_of(deps, id);
	if (meal.is_null()) throw meal_is_gone();
	PhotoAnalysis found;
	try {
		const std::optional<std::filesystem::path> photo = deps.photos.find(meal.at("photo_path").as_string());
		if (!photo) throw chains::Failure("photo-missing", false, "photo file missing");
		found = analyze_photo(deps.llm, *photo, unit.stop());
	} catch (const std::exception& error) {
		deps.database.with([&](db::Database& db) { update(db, id, failure(error.what())); });
		throw;
	}
	deps.database.with([&](db::Database& db) {
		update(db, id, Json::object({
			{ "description", found.description }, { "calories", found.calories }, { "items_json", found.items.dump() },
			{ "nutrients_json", found.nutrients.is_null() ? Json() : Json(found.nutrients.dump()) },
			{ "ai_status", "done" }, { "ai_error", nullptr },
		}));
	});
	unit.result(Json::object({ { "description", found.description }, { "calories", found.calories }, { "items", found.items }, { "nutrients", nutrients_in_envelope(found.nutrients) } }));
}

CalorieEstimate estimate(const MealDeps& deps, const std::string& food_name, chains::Step& unit) {
	CalorieEstimate found = estimate_calories(deps.llm, food_name, unit.stop());
	if (!found.calories) throw chains::Failure("not-estimable", false, "calorie estimate unavailable");
	unit.result(Json::object({ { "calories", *found.calories }, { "nutrients", nutrients_in_envelope(found.nutrients) } }));
	return found;
}

void estimate_whole_meal(const MealDeps& deps, const Question& question, chains::Step& unit) {
	const auto write = [&](const Json& result, const CalorieEstimate& found) {
		deps.database.with([&](db::Database& db) {
			const Json meal = find(db, question.meal_id);
			if (meal.is_null()) return;
			if (found.calories) update(db, question.meal_id, changes_of_whole_meal(meal, found));
			if (!has_photo(meal)) update(db, question.meal_id, result);		//写真のある食事の状態は、写真の解析が書く
		});
	};
	CalorieEstimate found;
	try {
		found = estimate(deps, question.food_name, unit);
	} catch (const std::exception& error) {
		write(failure(error.what()), {});
		throw;
	}
	write(finished(), found);
}

//待つ間に前の品が消されると番号がずれるので、名前も確かめる
bool is_waiting_item(const Json& item, const std::string& food_name) {
	return item.is_object() && item.at("name") == Json(food_name) && item.at("calories").is_null();
}

void estimate_addition(const MealDeps& deps, const Question& question, chains::Step& unit) {
	const CalorieEstimate found = estimate(deps, question.food_name, unit);
	deps.database.with([&](db::Database& db) {
		std::vector<Json> additions = read_additions(find(db, question.meal_id)).items();
		auto item = additions.end();
		if (question.addition_index < additions.size() && is_waiting_item(additions[question.addition_index], question.food_name)) {
			item = additions.begin() + static_cast<std::ptrdiff_t>(question.addition_index);
		} else {
			item = std::ranges::find_if(additions, [&](const Json& one) { return is_waiting_item(one, question.food_name); });
		}
		if (item == additions.end()) return;
		item->set("calories", *found.calories);
		update(db, question.meal_id, Json::object({ { "additions_json", Json(std::move(additions)).dump() } }));
	});
}

chains::Part part_of(const Question& question, Failing failing) {
	return {
		.name = question.kind == Question::Kind::photo ? "analyze" : "estimate", .is_required = failing == Failing::stops_chain,
		.failure = kLlmFailed, .after = "save", .effect = portus::UnitEffect::committed,
	};
}

//作業の一覧に出す情報
Json described(const Question& question) {
	if (question.kind == Question::Kind::photo) {
		return Json::object({ { "kind", "meal-vision" }, { "meal_id", question.meal_id }, { "title", "meal #" + js::to_string(Json(question.meal_id)) } });
	}
	return Json::object({ { "kind", "meal-calorie" }, { "meal_id", question.meal_id }, { "title", "kcal: " + js::slice_units(question.food_name, kTitleUnits) } });
}

void ask(const MealDeps& deps, const Question& question, Failing failing, chains::Step& step) {
	try {
		step.run(part_of(question, failing), [&](chains::Step& unit) {
			switch (question.kind) {
			case Question::Kind::photo: analyze_the_photo(deps, question.meal_id, unit); break;
			case Question::Kind::whole_meal: estimate_whole_meal(deps, question, unit); break;
			case Question::Kind::addition: estimate_addition(deps, question, unit); break;
			case Question::Kind::none: break;
			}
		});
	} catch (const std::exception& error) {
		if (question.kind != Question::Kind::photo) deps.log.warn("[meal#" + js::to_string(Json(question.meal_id)) + "] calorie estimate failed: " + error.what());
		if (failing == Failing::stops_chain) throw;
	}
}

}

Json meal_in_envelope(const Json& meal) {
	return chains::numbers_as_text(meal, { "lat", "lon" });
}

Question question_about(const Json& meal) {
	const double id = meal.at("id").as_number();
	return has_photo(meal) || name_of(meal).empty() ? Question::photo(id) : Question::whole_meal(id, name_of(meal));
}

void enqueue(const MealDeps& deps, const Question& question) {
	if (question.kind == Question::Kind::none) return;
	const std::string record = js::to_string(Json(question.meal_id));
	const chains::WorkPtr work = deps.chains.open(kMealLane, question.kind == Question::Kind::addition ? "" : record);
	work->writes_to(record);
	deps.queue.enqueue(described(question), [deps, question, work] {
		work->run([&](chains::Step& step) {
			ask(deps, question, Failing::is_reported, step);
			return Json::object({ { "meal", meal_in_envelope(row_of(deps, question.meal_id)) } });
		});
	});
}

void ask_in_turn(const MealDeps& deps, const Question& question, Failing failing, chains::Step& step) {
	if (question.kind == Question::Kind::none) return;
	step.plan(part_of(question, failing));
	jobs::QueueTurn turn(deps.queue, described(question));
	std::exception_ptr problem;		//行に残っているので、列の失敗には数えない
	try {
		turn.run(step.stop(), [&] {
			try {
				ask(deps, question, failing, step);
			} catch (const std::exception&) {
				problem = std::current_exception();
			}
		});
	} catch (const runtime::Stopped&) {
		//次の起動で積み直さない
		if (step.is_cancelled()) deps.database.with([&](db::Database& db) { stop_waiting(db, question.meal_id, "取り消しました"); });
		throw;
	}
	if (problem) std::rethrow_exception(problem);
}

void enqueue_unanalyzed(const MealDeps& deps) {
	const auto [meals, may_estimate] = deps.database.with([](db::Database& db) {
		return std::pair(list_unanalyzed(db), is_on(db, "meals_auto_vision"));
	});
	for (const Json& meal : meals.items()) {
		const bool has_calories = !meal.at("calories").is_null() || !meal.at("user_corrected_calories").is_null();
		if (has_photo(meal) || (may_estimate && !has_calories)) enqueue(deps, question_about(meal));
		else deps.database.with([&](db::Database& db) { update(db, meal.at("id").as_number(), finished()); });
	}
}

}
