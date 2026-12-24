// Domain: web-frontend
#pragma once
//全体検索の報告
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::clever_search_screen {

inline constexpr const char* kPath = "/ui/clever-search";

//answer は /api/clever-search/reports/:id の応答。番地の all に種類があれば、その引用を全部 (少しずつ) 出す
[[nodiscard]] Html report_view(const Visit& visit, const portus::Json& answer);

//DB の種類の名前 (dig → "Dig")。知らないものは、そのまま
[[nodiscard]] std::string source_name(const std::string& type);

}
