// Domain: memo-and-diary
#pragma once
//週報を裏で作る: 7 日分の日記・GitHub のコミット・数の合計から
#include <string>

#include "diary/diary_jobs.hpp"

namespace memoria::server::diary {

//week_start を含む週 (月曜から日曜)。deps.queue は週報の待ち行列
void enqueue_weekly(const DiaryDeps& deps, const std::string& week_start);
//前に終わったときに途中だった週報を積み直して、その週の始まりの日を返す
std::vector<std::string> enqueue_pending_weeklies(const DiaryDeps& deps);

}
