// Domain: web-frontend
#pragma once
//タスクの札 1 枚と、その並び
#include <span>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/tasks/board_place.hpp"

namespace memoria::server::ui::task_screen {

[[nodiscard]] Html task_cards(const BoardPlace& place, std::span<const portus::Json> tasks);

}
