// Domain: web-frontend
#pragma once
//見つけた本: 好きな著者とシリーズの新刊と、薦める本
#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::book_screen {

[[nodiscard]] Html releases_view(const Visit& visit);
[[nodiscard]] Html suggestions_view(const Visit& visit);

}
