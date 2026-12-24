// Domain: web-frontend
#pragma once
//読んだ本の取り込みと、週に 1 度の新刊のチェックの設定
#include <portus/json.hpp>

#include "ui/form.hpp"
#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::book_screen {

[[nodiscard]] Html import_form(const Visit& visit);
[[nodiscard]] Html settings_form(const portus::Json& config);
//フォームで変えたところだけを、いまの設定に重ねる
[[nodiscard]] portus::Json edited_config(const Form& form, portus::Json config);

}
