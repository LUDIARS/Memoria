// Domain: web-frontend
#pragma once
//設定 > 帰宅・出発: 知らせの決まりを 1 つずつ直す。API は全部の決まりを置き換える形なので、ここで 1 つだけを入れ替えて渡す
#include <string>

#include <portus/json.hpp>

#include "ui/form.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::presence_screen {

inline constexpr const char* kPath = "/ui/settings/home";

//presence は /api/home-presence。adds なら、新しい決まりの書き込み欄も出す
[[nodiscard]] Html rules_panel(const portus::Json& presence, bool adds);

//フォームの欄を、決まり 1 つにする
[[nodiscard]] portus::Json rule_from(const Form& form, const std::string& id);
//rules のうち番号が id のものを rule に替えた並び。rule が null なら、それを除く。無ければ、番号なしは後ろに足し、番号つきは std::invalid_argument
[[nodiscard]] portus::Json with_rule(const portus::Json& rules, const std::string& id, const portus::Json& rule);

}
