// Domain: web-frontend
#include "ui/tasks/card_view.hpp"

#include <cstdint>
#include <string>

#include <portus/util.hpp>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/tasks/board.hpp"
#include "ui/tasks/task_due.hpp"

namespace memoria::server::ui::task_screen {

using portus::Json;

namespace {

//書きかけの右の枠を消さないよう、押しても一覧だけを差し替える (part)。
//済んでいない札は、つまんで「済みにする」へ落とせる (tasks.js)。落とすと、札の中の /done のフォームを送る
constexpr Flag draggable{ "data-task" };

Html labels(const Json& task, std::int64_t now_ms) {
	Html out;
	if (task.at("status").as_string() == "doing") out += badge("進行中", "busy");
	if (!is_done(task) && is_past(task.at("due_at").as_string(), now_ms)) out += badge("期限切れ", "bad");
	if (task.at("creator_type").as_string() == "ai") out += badge("AI");
	for (const std::string& name : categories_of(task)) out += badge(name, "");
	return out;
}

Html card(const BoardPlace& place, const Json& task, std::int64_t now_ms) {
	const std::string id = plain(task.at("id"));
	const std::string& details = task.at("details").as_string();
	const Html finish = is_done(task) ? badge("済み") : action_button({ .action = "/ui/tasks/" + id + "/done", .label = "✓ 済みにする", .style = "ghost small", .part = "tasks" });
	return html(R"(<article id="task-{}" class="card task" {}>
<h3><a class="cover" href="{}" data-part="detail"><span class="muted">#{}</span> {}</a></h3>
<div class="labels">{}</div>{}<div class="foot"><span>期日: {}</span>{}</div></article>)",
		id, draggable(!is_done(task)), Link(place.with_opened(id).address()), id, task.at("title").as_string(), labels(task, now_ms),
		details.empty() ? Html() : html(R"(<p class="task-details">{}</p>)", details), due_text(task.at("due_at").as_string()), finish);
}

}

Html task_cards(const BoardPlace& place, std::span<const Json> tasks) {
	if (tasks.empty()) return empty_note("対象のタスクはありません");
	const std::int64_t now = portus::now_ms();
	Html out;
	for (const Json& task : tasks) out += card(place, task, now);
	return html(R"(<div class="task-list">{}</div>)", out);
}

}
