// Domain: web-frontend
#pragma once
//タスクの画面の中身: 上の切り替え・目標・分類・2 つの並び
#include "ui/markup.hpp"
#include "ui/tasks/board.hpp"

namespace memoria::server::ui::task_screen {

[[nodiscard]] Html board_view(const Board& board);

}
