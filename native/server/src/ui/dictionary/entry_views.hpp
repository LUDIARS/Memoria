// Domain: web-frontend
#pragma once
//辞書の一覧と、右に開くエントリ
#include <string>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::dictionary_screen {

inline constexpr const char* kPath = "/ui/database/dict";

//検索・追加・一覧・今後出さない語
[[nodiscard]] Html list_view(const Visit& visit);

//opened のエントリ。無ければ空
[[nodiscard]] Html detail_view(const Visit& visit, const std::string& opened);

}
