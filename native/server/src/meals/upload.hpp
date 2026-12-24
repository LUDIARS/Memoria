// Domain: environment-sensing
#pragma once
//POST /api/meals: 写真を受け取って、食べた日時と場所を決めて記録する
#include <cstddef>

#include <portus/http.hpp>

#include "meals/meal_jobs.hpp"

namespace memoria::server::meals {

//写真の上限 (12 MiB) を少し超えたものにも理由を返せるよう、本文は余分に受け取る
inline constexpr std::size_t kMaxUploadBytes = 16 * 1024 * 1024;

[[nodiscard]] portus::Reply add_with_photo(const MealDeps& deps, const portus::RequestContext& ctx);

}
