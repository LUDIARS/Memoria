// Domain: environment-sensing
#include "meals/additions.hpp"

#include <cmath>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/date_parse.hpp"
#include "js/text.hpp"
#include "meals/input.hpp"
#include "meals/store.hpp"

namespace memoria::server::meals {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxNameUnits = 200;

Json or_null(const std::optional<double>& value) {
	return value ? Json(*value) : Json();
}

std::string iso(std::int64_t at_ms) {
	return js::iso_string(static_cast<double>(at_ms));
}

Reply add(const MealDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	std::string name;
	bool wants_estimate = false;
	std::size_t index = 0;
	Reply reply = deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_enabled")) return http::error_reply("meals are disabled", 403);
		const Json meal = find(db, id);
		if (meal.is_null()) return http::error_reply("not found", 404);
		const std::optional<Json> body = read_body(ctx);
		if (!body) return http::error_reply("json body required", 400);
		name = std::string(portus::ecma_trim(body->at("name").as_string()));
		if (name.empty()) return http::error_reply("name (string) required", 400);
		if (portus::utf16_length(name) > kMaxNameUnits) return http::error_reply("name too long (max " + std::to_string(kMaxNameUnits) + ")", 400);
		const std::optional<double> calories = read_calories(body->at("calories"));

		Json additions = read_additions(meal);
		index = additions.items().size();
		additions.push_back(Json::object({ { "name", name }, { "calories", or_null(calories) }, { "added_at", iso(read_time(body->at("added_at")).value_or(portus::now_ms())) } }));
		update(db, id, Json::object({ { "additions_json", additions.dump() } }));
		wants_estimate = !calories && is_on(db, "meals_auto_vision");
		return meal_reply(find(db, id));
	});
	if (wants_estimate) enqueue_calorie_estimate(deps, id, static_cast<int>(index), name);
	return reply;
}

//書かれていて、値として読めるものだけを変える
void apply(const Json& body, Json& addition) {
	if (const auto name = non_empty(body.at("name").as_string())) addition.set("name", js::slice_units(*name, kMaxNameUnits));
	const Json* const calories = body.find("calories");
	if (calories && calories->is_null()) addition.set("calories", nullptr);
	else if (const auto number = read_calories(body.at("calories"))) addition.set("calories", *number);
	if (const auto added_at = read_time(body.at("added_at"))) addition.set("added_at", iso(*added_at));
}

//change(要求, 品の並び, 番号) は、断るときだけ応答を返す
template <class Change>
Reply change_one(const MealDeps& deps, const RequestContext& ctx, Change change) {
	const double id = http::number_param(ctx, "id");
	const double index = http::number_param(ctx, "idx");
	return deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_enabled")) return http::error_reply("meals are disabled", 403);
		const Json meal = find(db, id);
		if (meal.is_null()) return http::error_reply("not found", 404);
		std::vector<Json> additions = read_additions(meal).items();
		if (!(index >= 0 && index < static_cast<double>(additions.size())) || std::trunc(index) != index) return http::error_reply("index out of range", 400);
		if (std::optional<Reply> refusal = change(ctx, additions, static_cast<std::size_t>(index))) return std::move(*refusal);
		update(db, id, Json::object({ { "additions_json", additions.empty() ? Json() : Json(Json(std::move(additions)).dump()) } }));
		return meal_reply(find(db, id));
	});
}

Reply edit(const MealDeps& deps, const RequestContext& ctx) {
	return change_one(deps, ctx, [](const RequestContext& request, std::vector<Json>& additions, std::size_t index) -> std::optional<Reply> {
		const std::optional<Json> body = read_body(request);
		if (!body) return http::error_reply("json body required", 400);
		apply(*body, additions[index]);
		return std::nullopt;
	});
}

Reply erase(const MealDeps& deps, const RequestContext& ctx) {
	return change_one(deps, ctx, [](const RequestContext&, std::vector<Json>& additions, std::size_t index) -> std::optional<Reply> {
		additions.erase(additions.begin() + static_cast<std::ptrdiff_t>(index));
		return std::nullopt;
	});
}

}

Json read_additions(const Json& meal) {
	try {
		Json additions = Json::parse(meal.at("additions_json").as_string());
		return additions.is_array() ? additions : Json::array();
	} catch (const portus::JsonError&) {
		return Json::array();
	}
}

http::Routes addition_routes(const MealDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const MealDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("POST", "/api/meals/{id}/additions", add),
		route("PATCH", "/api/meals/{id}/additions/{idx}", edit),
		route("DELETE", "/api/meals/{id}/additions/{idx}", erase),
	};
}

}
