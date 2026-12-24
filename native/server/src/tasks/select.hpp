// Domain: task-management
#pragma once
//知らせに載せるタスクを選ぶ (server/shared/task-select.ts)。LINE・Discord・帰宅と出発の知らせが同じ条件を使う
#include <cstdint>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "tasks/actio_tasks.hpp"

namespace memoria::server::tasks {

enum class Deadline {
	any,
	due_today_or_overdue,		//今日が締切か、期限の切れたもの。期日の無いものは含まない
};

struct Filter {
	std::vector<std::string> categories = { "all" };		//どれかが付いたタスク。"all" があるか空なら全部
	Deadline deadline = Deadline::due_today_or_overdue;
};

//画面や保存した値から作る。読めない項目は既定に戻す
[[nodiscard]] Filter filter_from(const portus::Json& value);
//{ categories, deadline }。保存する形
[[nodiscard]] portus::Json to_json(const Filter& filter);

//タスクに付いた分類。行にはコンマ区切りで入っている
[[nodiscard]] std::vector<std::string> category_names(const portus::Json& task);

[[nodiscard]] bool matches(const portus::Json& task, const Filter& filter, std::int64_t now_ms);

//条件に合う、済んでいない普通のタスク。期日の近い順、期日の無いものは最後
[[nodiscard]] std::vector<portus::Json> select_active(const ActioTasks& tasks, const Filter& filter, std::int64_t now_ms);

}
