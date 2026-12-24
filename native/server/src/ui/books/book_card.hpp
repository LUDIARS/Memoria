// Domain: web-frontend
#pragma once
//本・新刊・薦める本に共通の札
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::book_screen {

//book は title・authors・coverUrl を持つもの。about は著者の下に、actions は札のいちばん下に出す
[[nodiscard]] Html book_card(std::string_view id, const portus::Json& book, const Html& about, const Html& actions);

}
