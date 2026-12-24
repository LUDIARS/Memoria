// Domain: web-frontend
#pragma once
//設定 > 連携 / API key の、1 つずつの枠
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::connection_screen {

inline constexpr const char* kPath = "/ui/settings/api";

//config は /api/llm/config の "config"
[[nodiscard]] Html openai_panel(const portus::Json& config);
//settings は /api/diary/settings、checked_token は /api/diary/test-github の応答 (null なら、まだ確かめていない)
[[nodiscard]] Html github_panel(const portus::Json& settings, const portus::Json& checked_token);
//settings は /api/tracks/settings
[[nodiscard]] Html track_drawing_panel(const portus::Json& settings);
//settings は /api/activity/settings
[[nodiscard]] Html steam_panel(const portus::Json& settings);
//status は /api/personality-export/status。new_token は、いま作ったばかりのときだけ入れる
[[nodiscard]] Html personality_panel(const portus::Json& status, const std::string& new_token);

}
