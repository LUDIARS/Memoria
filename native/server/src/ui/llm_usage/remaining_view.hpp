// Domain: web-frontend
#pragma once
//契約の残り。Concordia に聞くので、画面を開いたあとに取りに行く
#include "ui/llm_usage/llm_place.hpp"
#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::llm_screen {

//開いた画面に置く場所
[[nodiscard]] Html remaining_to_load(const LlmPlace& place);
[[nodiscard]] Html remaining_part(const Visit& visit, const LlmPlace& place);

}
