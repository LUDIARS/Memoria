// Domain: memo-and-diary
#pragma once
//摂ったカロリーと、基礎代謝・歩いた分の差し引き
#include <optional>

#include <portus/json.hpp>

#include "settings/store.hpp"

namespace memoria::server::diary {

//設定の user.* (年齢・性別・体重・身長) が揃っていなければ null。intake は食事の合計 (無ければ nullopt)
[[nodiscard]] portus::Json calorie_balance(const settings::Values& values, std::optional<double> intake, double walked_m);

}
