// Domain: web-frontend
#pragma once
//月の暦と、その月の週報の一覧
#include "ui/diary/diary_place.hpp"
#include "ui/diary/writing_state.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

[[nodiscard]] Html calendar_view(const Visit& visit, const DiaryPlace& place, const MonthDays& month, const WritingQueue& queue);
[[nodiscard]] Html week_list_view(const Visit& visit, const DiaryPlace& place, const MonthDays& month, const WritingQueue& queue);

}
