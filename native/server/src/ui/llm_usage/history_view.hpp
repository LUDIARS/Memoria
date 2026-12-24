// Domain: web-frontend
#pragma once
//日ごと・週ごとの推移と、手元の道具の数
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::llm_screen {

[[nodiscard]] Html weekly_panel(const portus::Json& weeks);
[[nodiscard]] Html daily_panel(const portus::Json& days);
//スキル・記憶・Genius・手元の LLM。history の先頭がいちばん新しい
[[nodiscard]] Html inventory_panel(const portus::Json& history);

}
