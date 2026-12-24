// Domain: web-frontend
#pragma once
//会話ごとの使用量
#include <cstddef>

#include <portus/json.hpp>

#include "ui/llm_usage/llm_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::llm_screen {

[[nodiscard]] Html sessions_panel(const portus::Json& dashboard, const LlmPlace& place, std::size_t offset);

}
