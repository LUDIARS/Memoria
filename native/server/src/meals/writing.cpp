// Domain: environment-sensing
#include "meals/writing.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "meals/additions.hpp"
#include "meals/input.hpp"
#include "meals/store.hpp"

namespace memoria::server::meals {

using portus::Json;

namespace {

constexpr std::size_t kMaxNameUnits = 200;

bool is_finite_number(const Json& value) {
	return value.is_number() && std::isfinite(value.as_number());
}

std::string iso(std::int64_t at_ms) {
	return js::iso_string(static_cast<double>(at_ms));
}

Json or_null(const std::optional<double>& value) {
	return value ? Json(*value) : Json();
}

//文字列なら、空白を除いた値 (空なら null) にする
void set_text(const Json& body, const char* name, Json& changes) {
	const Json& value = body.at(name);
	if (!value.is_string()) return;
	const std::optional<std::string> text = non_empty(value.as_string());
	changes.set(name, text ? Json(*text) : Json());
}

bool is_written_null(const Json& body, const char* name) {
	const Json* const value = body.find(name);
	return value && value->is_null();
}

Json changes_of(const Json& body) {
	Json changes = Json::object();
	set_text(body, "user_note", changes);
	set_text(body, "user_corrected_description", changes);
	const Json& calories = body.at("user_corrected_calories");
	if (is_written_null(body, "user_corrected_calories")) changes.set("user_corrected_calories", nullptr);
	else if (is_finite_number(calories)) changes.set("user_corrected_calories", lapilli::js_math::js_round(calories.as_number()));
	if (const auto eaten_at = read_time(body.at("eaten_at"))) {
		changes.set("eaten_at", iso(*eaten_at));
		changes.set("eaten_at_source", "manual");
	}
	const Json& lat = body.at("lat");
	const Json& lon = body.at("lon");
	const bool clears_place = is_written_null(body, "lat") && is_written_null(body, "lon");
	if (clears_place || (is_finite_number(lat) && is_finite_number(lon))) {
		changes.set("lat", lat);
		changes.set("lon", lon);
		changes.set("location_source", clears_place ? "none" : kManualSource);
		changes.set("location_label", clears_place ? Json() : Json(kManualLabel));
	}
	return changes;
}

//内容を直してカロリーを消したら、「推定し直して」の合図。推定する名前を返す
std::optional<std::string> name_to_estimate(const Json& before, const Json& after, const Json& changes) {
	const Json* const description = changes.find("user_corrected_description");
	if (!description || *description == before.at("user_corrected_description") || !is_written_null(changes, "user_corrected_calories")) return std::nullopt;
	const Json& corrected = after.at("user_corrected_description");
	const std::string& name = js::truthy(corrected) ? corrected.as_string() : after.at("description").as_string();
	return name.empty() ? std::nullopt : std::optional(name);
}

std::string addition_name(const Json& body) {
	std::string name(portus::ecma_trim(body.at("name").as_string()));
	if (name.empty()) throw chains::invalid_argument("name (string) required");
	if (portus::utf16_length(name) > kMaxNameUnits) throw chains::invalid_argument("name too long (max " + std::to_string(kMaxNameUnits) + ")");
	return name;
}

std::string manual_description(const Json& body) {
	std::optional<std::string> description = non_empty(body.at("description").as_string());
	if (!description) throw chains::invalid_argument("description (string) required");
	return *std::move(description);
}

}

void require_enabled(db::Database& db) {
	if (!is_on(db, "meals_enabled")) throw chains::forbidden("meals are disabled");
}

Json require_meal(db::Database& db, double id) {
	Json meal = find(db, id);
	if (meal.is_null()) throw chains::not_found("not found");
	return meal;
}

void check_manual(const Json& body) {
	(void)manual_description(body);
}

void check_addition(const Json& body) {
	(void)addition_name(body);
}

Written add_by_hand(db::Database& db, const Json& body) {
	NewMeal meal;
	meal.description = manual_description(body);
	const std::optional<std::int64_t> eaten_at = read_time(body.at("eaten_at"));
	const std::int64_t at_ms = eaten_at.value_or(portus::now_ms());
	const Json& lat = body.at("lat");
	const Json& lon = body.at("lon");
	meal.eaten_at = iso(at_ms);
	meal.eaten_at_source = eaten_at ? "manual" : "post";
	meal.location = locate(db, is_finite_number(lat) && is_finite_number(lon) ? std::optional(Point{ lat.as_number(), lon.as_number() }) : std::nullopt, std::nullopt, at_ms);
	meal.calories = read_calories(body.at("calories"));
	const bool wants_estimate = !meal.calories && is_on(db, "meals_auto_vision");
	meal.ai_status = wants_estimate ? "pending" : "done";
	meal.user_note = non_empty(body.at("user_note").as_string());
	const auto id = static_cast<double>(insert(db, meal));
	return { find(db, id), wants_estimate ? Question::whole_meal(id, *meal.description) : Question::none(id) };
}

Written edit(db::Database& db, double id, const Json& body) {
	const Json before = require_meal(db, id);
	const Json changes = changes_of(body);
	update(db, id, changes);
	Json after = find(db, id);
	std::optional<std::string> name;
	if (is_on(db, "meals_auto_vision")) name = name_to_estimate(before, after, changes);
	return { std::move(after), name ? Question::whole_meal(id, *name) : Question::none(id) };
}

Written add_addition(db::Database& db, double id, const Json& body) {
	const Json meal = require_meal(db, id);
	const std::string name = addition_name(body);
	const std::optional<double> calories = read_calories(body.at("calories"));
	Json additions = read_additions(meal);
	const std::size_t index = additions.items().size();
	additions.push_back(Json::object({ { "name", name }, { "calories", or_null(calories) }, { "added_at", iso(read_time(body.at("added_at")).value_or(portus::now_ms())) } }));
	update(db, id, Json::object({ { "additions_json", additions.dump() } }));
	const bool wants_estimate = !calories && is_on(db, "meals_auto_vision");
	return { find(db, id), wants_estimate ? Question::addition(id, index, name) : Question::none(id) };
}

Written analyze_again(db::Database& db, double id) {
	Question next = question_about(require_meal(db, id));
	update(db, id, Json::object({ { "ai_status", "pending" }, { "ai_error", nullptr } }));
	return { find(db, id), std::move(next) };
}

}
