// Domain: web-frontend
#pragma once
//食事の登録・直し・後から足した品のフォームと、送られてきた欄から API へ渡す本文を作る所
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "ui/form.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::meal_screen {

//写真 1 枚の登録。いくつも選んだときは、meals.js が 1 枚ずつこのフォームを出す
[[nodiscard]] Html photo_form(bool has_map);
[[nodiscard]] Html manual_form(bool has_map);
[[nodiscard]] Html edit_form(const portus::Json& meal, bool has_map);
[[nodiscard]] Html addition_form(const std::string& action, const std::string& card, const portus::Json& addition);

//緯度と経度の片方だけなら std::invalid_argument
void require_whole_place(const Form& form);

[[nodiscard]] portus::Json manual_body(const Form& form);
//写真を登録したあとに直す分。無ければ空の object
[[nodiscard]] portus::Json photo_corrections(const Form& form);
//開いたときと違う欄だけ
[[nodiscard]] portus::Json changed_fields(const Form& form, const portus::Json& meal);
[[nodiscard]] portus::Json addition_body(const Form& form, bool is_new);

}
