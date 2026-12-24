// Domain: web-frontend
#pragma once
//タスクの期日。日だけのもの ("2026-01-05") と、時刻まであるもの (この PC の時間帯か UTC) が来る
#include <cstdint>
#include <string>
#include <string_view>

namespace memoria::server::ui::task_screen {

//"2026/1/5 (月) 09:00"。無ければ「期日未設定」、読めなければ元の文字
[[nodiscard]] std::string due_text(std::string_view due);
//明日より先か。期日の無いものは「いま見るもの」の側に置く
[[nodiscard]] bool is_after_today(std::string_view due, std::int64_t now_ms);
[[nodiscard]] bool is_past(std::string_view due, std::int64_t now_ms);

//<input type="datetime-local"> に入れる形。読めなければ空
[[nodiscard]] std::string due_field(std::string_view due);
//今日から days 日あとの終わり (23:59)
[[nodiscard]] std::string end_of_day(int days);
//今週の土曜まであと何日か (土曜なら 0)
[[nodiscard]] int days_to_saturday(std::int64_t now_ms);

}
