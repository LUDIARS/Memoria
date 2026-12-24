// Domain: web-frontend
#pragma once
//開いた 1 週の週報
#include "ui/diary/diary_place.hpp"
#include "ui/diary/writing_state.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

[[nodiscard]] Html week_view(const Visit& visit, const DiaryPlace& place, const WritingQueue& queue);

}
