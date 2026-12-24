// Domain: task-management
#pragma once
//タスクを作る・直す。Actio へ書いたあと、その日の日記のメモと活動の記録に残す (server/shared/task-registration.ts・task-mutation.ts)。
//画面・LINE・Discord のどこから作っても、ここを通す
#include <cstdint>
#include <functional>
#include <string>

#include <portus/json.hpp>

#include "activity/events.hpp"
#include "tasks/actio_tasks.hpp"

namespace memoria::server::tasks {

struct JournalDeps {
	db::SharedDatabase& database;
	const ActioTasks& tasks;
	std::function<void(db::Database&, const std::string& line, std::int64_t now_ms)> note_in_diary;		//その日の日記のメモに 1 行足す
	std::function<void(db::Database&, const activity::NewEvent&)> record;
};

//作ったタスクの行。title は空でないこと
[[nodiscard]] portus::Json create_task(const JournalDeps& deps, const portus::Json& input, std::int64_t now_ms);

//直したあとの行。無ければ null。AI が作ったタスクの期日を人が動かしたら、人のタスクにする
[[nodiscard]] portus::Json change_task(const JournalDeps& deps, double id, const portus::Json& patch, std::int64_t now_ms);

}
