// Domain: environment-sensing
#pragma once
//食事に後から足した品 (meals.additions_json)。[{ name, calories, added_at }]
#include <cstddef>
#include <optional>

#include <portus/json.hpp>

#include "http/route_table.hpp"
#include "meals/meal_jobs.hpp"

namespace memoria::server::meals {

//meal の行から読む。無い・読めなければ空の並び
[[nodiscard]] portus::Json read_additions(const portus::Json& meal);

//PATCH・DELETE /api/meals/{id}/additions/{idx}。足す口は routes.cpp
[[nodiscard]] http::Routes addition_routes(const MealDeps& deps);

}
