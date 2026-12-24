// Domain: web-frontend
#include "ui/tasks/editor_view.hpp"

#include <array>
#include <string>
#include <string_view>

#include <portus/util.hpp>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/tasks/task_due.hpp"

namespace memoria::server::ui::task_screen {

using portus::Json;

namespace {

constexpr std::array kKinds = std::to_array<Choice>({ { "task", "📝 タスク (短期の作業)" }, { "goal", "🎯 目標 (中長期で達成したいこと)" } });
constexpr std::array kStatuses = std::to_array<Choice>({ { "todo", "TODO" }, { "doing", "進行中" }, { "done", "済み" } });

//tasks.js が、期日の欄に入れる
Html due_shortcut(std::string_view label, int days) {
	return html(R"(<button type="button" class="ghost small" data-due="{}">{}</button>)", end_of_day(days), label);
}

Html due_input(std::string_view due) {
	const std::string shown = due_field(due);
	return html(R"(<label class="field">期日<input type="datetime-local" name="due_at" value="{}"></label><input type="hidden" name="shown_due_at" value="{}">
<div class="toolbar">{}{}{}</div>)", shown, shown, due_shortcut("今日", 0), due_shortcut("明日", 1), due_shortcut("今週末", days_to_saturday(portus::now_ms())));
}

Html category_input(const Board& board) {
	Html options;
	for (const std::string& name : board.category_choices) options += html(R"(<option value="{}"></option>)", name);
	return html(R"(<label class="field">カテゴリ (カンマ区切りで複数)<input type="text" name="category" value="{}" list="task-category-choices" placeholder="例: 開発, 学習"></label><datalist id="task-category-choices">{}</datalist>)",
		board.opened.at("category").as_string(), options);
}

Html form(const Board& board, const std::string& action) {
	const Json& task = board.opened;
	const std::string& status = task.at("status").as_string();
	return html(R"(<form class="foundation-form" method="post" action="{}">
<label class="field">種別<select name="kind">{}</select></label>
<label class="field">タスク内容<input type="text" name="title" value="{}" required></label>
{}<label class="field">ステータス<select name="status">{}</select></label>{}
<label class="field">メモ<textarea name="details" rows="6">
{}</textarea></label><div class="actions"><button data-while="保存中…">保存</button></div></form>)",
		Link(action), choices(kKinds, is_goal(task) ? "goal" : "task"), task.at("title").as_string(), due_input(task.at("due_at").as_string()),
		choices(kStatuses, status.empty() ? "todo" : status), category_input(board), task.at("details").as_string());
}

Html other_actions(const Json& task, const std::string& base) {
	const Html finish = is_done(task) ? Html() : action_button({ .action = base + "/done", .label = "✓ 済みにする" });
	return html(R"(<div class="actions">{}{}{}</div>)", finish, action_button({ .action = base + "/share", .label = "Actio にシェア", .part = "notices" }),
		action_button({ .action = base + "/delete", .label = "削除", .style = "danger", .question = "このタスクを削除しますか？" }));
}

}

Html editor_view(const Board& board) {
	const std::string close = board.place.with_opened("").address();
	if (board.place.opened == "new") return detail_panel("追加", close, form(board, "/ui/tasks/add"));
	if (board.opened.is_null()) return {};
	const std::string id = plain(board.opened.at("id"));
	const std::string base = "/ui/tasks/" + id;
	const std::string title = (is_goal(board.opened) ? "目標を変更 #" : "タスクを変更 #") + id;
	return detail_panel(title, close, html(R"({}{})", form(board, base + "/save"), other_actions(board.opened, base)));
}

}
