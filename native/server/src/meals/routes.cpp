// Domain: environment-sensing
#include "meals/routes.hpp"

#include <cmath>
#include <exception>
#include <string>

#include <lapilli/js_math.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "meals/additions.hpp"
#include "meals/input.hpp"
#include "meals/store.hpp"
#include "meals/upload.hpp"

namespace memoria::server::meals {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kMaxListed = 500;

bool is_finite_number(const Json& value) {
	return value.is_number() && std::isfinite(value.as_number());
}

Reply disabled() {
	return http::error_reply("meals are disabled", 403);
}

Reply hidden() {
	return http::error_reply("meals are hidden", 403);
}

Reply not_found() {
	return http::error_reply("not found", 404);
}

//POST /api/meals/manual: 写真の無い食事
Reply add_by_hand(const MealDeps& deps, const RequestContext& ctx) {
	NewMeal meal;
	std::int64_t id = 0;
	bool wants_estimate = false;
	Reply reply = deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_enabled")) return disabled();
		const std::optional<Json> body = read_body(ctx);
		if (!body) return http::error_reply("json body required", 400);
		meal.description = non_empty(body->at("description").as_string());
		if (!meal.description) return http::error_reply("description (string) required", 400);
		const std::optional<std::int64_t> eaten_at = read_time(body->at("eaten_at"));
		const std::int64_t at_ms = eaten_at.value_or(portus::now_ms());
		const Json& lat = body->at("lat");
		const Json& lon = body->at("lon");
		meal.eaten_at = js::iso_string(static_cast<double>(at_ms));
		meal.eaten_at_source = eaten_at ? "manual" : "post";
		meal.location = locate(db, is_finite_number(lat) && is_finite_number(lon) ? std::optional(Point{ lat.as_number(), lon.as_number() }) : std::nullopt, std::nullopt, at_ms);
		meal.calories = read_calories(body->at("calories"));
		meal.ai_status = meal.calories ? "done" : "pending";
		meal.user_note = non_empty(body->at("user_note").as_string());
		id = insert(db, meal);
		wants_estimate = !meal.calories && is_on(db, "meals_auto_vision");
		return meal_reply(find(db, static_cast<double>(id)), 201);
	});
	if (wants_estimate) enqueue_calorie_estimate(deps, static_cast<double>(id), kWholeMeal, *meal.description);
	return reply;
}

Reply list_meals(const MealDeps& deps, const RequestContext& ctx) {
	const Period period{ http::text_query(ctx, "from"), http::text_query(ctx, "to") };
	const double limit = http::js_min(http::number_query(ctx, "limit", 100), kMaxListed);
	const double offset = http::js_max(http::number_query(ctx, "offset", 0), 0);
	return deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_visible")) return http::json_reply(Json::object({ { "meals", Json::array() }, { "total", 0 } }));
		return http::json_reply(Json::object({ { "meals", list(db, period, limit, offset) }, { "total", count(db, period) } }));
	});
}

//見せてよければ meal に行を入れる。だめなら、断る応答を返す
std::optional<Reply> find_visible(const MealDeps& deps, const RequestContext& ctx, Json& meal) {
	return deps.database.with([&](db::Database& db) -> std::optional<Reply> {
		if (!is_on(db, "meals_visible")) return hidden();
		meal = find(db, http::number_param(ctx, "id"));
		return meal.is_null() ? std::optional(not_found()) : std::nullopt;
	});
}

Reply show(const MealDeps& deps, const RequestContext& ctx) {
	Json meal;
	if (auto refusal = find_visible(deps, ctx, meal)) return std::move(*refusal);
	return meal_reply(meal);
}

Reply show_photo(const MealDeps& deps, const RequestContext& ctx) {
	Json meal;
	if (auto refusal = find_visible(deps, ctx, meal)) return std::move(*refusal);
	const std::string& name = meal.at("photo_path").as_string();
	if (name.empty()) return http::error_reply("no photo", 404);
	std::optional<std::string> bytes = deps.photos.read(name);
	if (!bytes) return http::error_reply("photo missing", 404);
	return Reply(200, std::move(*bytes), { { "content-type", std::string(photo_content_type(name)) }, { "cache-control", "private, max-age=86400" } });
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
		changes.set("eaten_at", js::iso_string(static_cast<double>(*eaten_at)));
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

Reply edit(const MealDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	std::optional<std::string> estimated;
	Reply reply = deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_enabled")) return disabled();
		const Json before = find(db, id);
		if (before.is_null()) return not_found();
		const std::optional<Json> body = read_body(ctx);
		if (!body) return http::error_reply("json body required", 400);
		const Json changes = changes_of(*body);
		update(db, id, changes);
		const Json after = find(db, id);
		if (is_on(db, "meals_auto_vision")) estimated = name_to_estimate(before, after, changes);
		return meal_reply(after);
	});
	if (estimated) enqueue_calorie_estimate(deps, id, kWholeMeal, *estimated);
	return reply;
}

Reply erase(const MealDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	std::string photo;
	Reply reply = deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_enabled")) return disabled();
		const Json meal = find(db, id);
		if (meal.is_null()) return not_found();
		photo = meal.at("photo_path").as_string();
		remove(db, id);
		return http::json_reply(Json::object({ { "ok", true } }));
	});
	try {
		deps.photos.remove(photo);
	} catch (const std::exception& error) {
		deps.log.warn("[meal#" + js::to_string(Json(id)) + "] failed to delete photo: " + error.what());
	}
	return reply;
}

Reply analyze_again(const MealDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	bool is_accepted = false;
	Reply reply = deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_enabled")) return disabled();
		if (find(db, id).is_null()) return not_found();
		update(db, id, Json::object({ { "ai_status", "pending" }, { "ai_error", nullptr } }));
		is_accepted = true;
		return http::json_reply(Json::object({ { "meal", find(db, id) }, { "queued", true } }));
	});
	if (is_accepted) enqueue_photo_analysis(deps, id);
	return reply;
}

}

http::Routes routes(const MealDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const MealDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	http::Routes out = {
		route("POST", "/api/meals", add_with_photo).with_body_limit(kMaxUploadBytes),
		route("POST", "/api/meals/manual", add_by_hand),
		route("GET", "/api/meals", list_meals),
		route("GET", "/api/meals/{id}", show),
		route("GET", "/api/meals/{id}/photo", show_photo),
		route("PATCH", "/api/meals/{id}", edit),
		route("DELETE", "/api/meals/{id}", erase),
		route("POST", "/api/meals/{id}/reanalyze", analyze_again),
	};
	http::append(out, addition_routes(deps));
	return out;
}

}
