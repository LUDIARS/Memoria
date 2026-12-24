// Domain: web-frontend
#pragma once
//開いた 1 日の日記
#include <string>

#include <portus/json.hpp>

#include "ui/diary/diary_place.hpp"
#include "ui/diary/writing_state.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

//日記の全部 (書いた文・外部節・メモ・材料)
[[nodiscard]] Html day_view(const Visit& visit, const DiaryPlace& place, const WritingQueue& queue);
//書いている間に取り直す所だけ
[[nodiscard]] Html day_progress(const Visit& visit, const DiaryPlace& place, const WritingQueue& queue);

}
