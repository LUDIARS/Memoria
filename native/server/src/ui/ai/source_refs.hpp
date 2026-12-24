#pragma once
//記事やネタの元になった記録 (コミット・プロンプトなど) の印
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::ai_screen {

//source_refs は JSON の配列の文字列。無いか読めなければ空
[[nodiscard]] Html source_badges(const portus::Json& source_refs);

}
