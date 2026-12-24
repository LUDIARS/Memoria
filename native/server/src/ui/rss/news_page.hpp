// Domain: web-frontend
#pragma once
//ニュースの画面の、中の切り替えと「全部を取り直す」の付いた枠
#include <string>
#include <string_view>

#include <portus/http.hpp>
#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::rss_screen {

inline constexpr const char* kPath = "/ui/rss";

//view は中の切り替えの名前 ("latest")。始めの「ダイジェスト」は空
[[nodiscard]] std::string view_address(std::string_view view);
[[nodiscard]] portus::Reply show_view(const Visit& visit, std::string_view view, const Html& body);

//フィードの種類の印
[[nodiscard]] std::string_view kind_label(const portus::Json& kind);

}
