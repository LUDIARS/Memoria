// Domain: web-frontend
#pragma once
//タスクの追加と編集のフォーム (右の枠)
#include "ui/markup.hpp"
#include "ui/tasks/board.hpp"

namespace memoria::server::ui::task_screen {

//開いているものが無ければ空
[[nodiscard]] Html editor_view(const Board& board);

}
