// Domain: environment-sensing
#pragma once
///api/meals: 食事の記録 (写真・日時・場所・カロリー)。仕様は spec/interface/meal.md
#include "http/route_table.hpp"
#include "meals/meal_jobs.hpp"

namespace memoria::server::meals {

[[nodiscard]] http::Routes routes(const MealDeps& deps);

}
