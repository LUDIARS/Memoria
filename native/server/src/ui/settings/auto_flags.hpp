// Domain: web-frontend
#pragma once
//AI に自動でやらせる範囲の入り切り。設定 > AI / モデルと、はじめての案内の 2 枚目が使う
#include <portus/json.hpp>

#include "ui/form.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui {

//settings は /api/privacy/settings の "settings"
[[nodiscard]] Html auto_flag_fields(const portus::Json& settings);
//PATCH /api/privacy/settings に渡す形
[[nodiscard]] portus::Json auto_flag_patch(const Form& form);

}
