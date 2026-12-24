// Domain: web-frontend
#pragma once
//ドメインの一覧と、右に開く 1 件
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::domain_screen {

inline constexpr const char* kPath = "/ui/database/domain";

//found は /api/domains の応答 (番地の q で絞ったもの)。訪問の回数は、ここにしか無い
[[nodiscard]] Html list_view(const Visit& visit, const portus::Json& found);

//opened のドメイン。無ければ空
[[nodiscard]] Html detail_view(const Visit& visit, const portus::Json& found, const std::string& opened);

}
