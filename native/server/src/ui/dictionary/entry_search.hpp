// Domain: web-frontend
#pragma once
//辞書に、もうその語があるか
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::dictionary_screen {

//同じ語のエントリ。無ければ null
[[nodiscard]] portus::Json find_entry(const Visit& visit, std::string_view term);

}
