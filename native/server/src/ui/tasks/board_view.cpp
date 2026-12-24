// Domain: web-frontend
#include "ui/tasks/board_view.hpp"

#include <string>
#include <string_view>

#include "ui/address.hpp"
#include "ui/parts.hpp"
#include "ui/tasks/card_view.hpp"

namespace memoria::server::ui::task_screen {

namespace {

Html menu_link(const BoardPlace& place, std::string_view label, bool is_active) {
	return html(R"(<a class="{}" href="{}">{}</a>)", is_active ? "button" : "button ghost", Link(place.address()), label);
}

Html top_bar(const BoardPlace& place) {
	const BoardPlace closed = place.with_opened("");
	return html(R"(<div class="toolbar"><nav class="toolbar task-menu" aria-label="済みかどうか">{}{}</nav><span class="grow"></span><a class="button" href="{}" data-part="detail">+ 追加</a></div>)",
		menu_link(closed.with_done(false), "TODO", !place.shows_done), menu_link(closed.with_done(true), "完了済み", place.shows_done), Link(place.with_opened("new").address()));
}

Html category_link(const BoardPlace& target, std::string_view label, int count, bool is_active) {
	return html(R"(<a class="{}" href="{}">{}<span class="count">{}</span></a>)", is_active ? "active" : "", Link(target.address()), label, count);
}

Html category_item(const BoardPlace& closed, const std::string& name, int count) {
	const Html remove = action_button({
		.action = "/ui/tasks/categories/remove", .label = "✕", .style = "ghost small", .question = "カテゴリ「" + name + "」を一覧から外しますか？ (付いているタスクはそのままです)", .fields = { { "name", name } }, .part = "tasks",
	});
	return html(R"(<li class="task-category">{}{}</li>)", category_link(closed.with_category(name), name, count, closed.category == name), remove);
}

Html category_side(const Board& board) {
	const BoardPlace closed = board.place.with_opened("");
	Html items = html(R"(<li>{}</li>)", category_link(closed.with_category(""), "全カテゴリ", board.unfinished, closed.category.empty() && !closed.is_uncategorized));
	if (board.uncategorized > 0 || closed.is_uncategorized) items += html(R"(<li>{}</li>)", category_link(closed.with_uncategorized(), "未分類", board.uncategorized, closed.is_uncategorized));
	for (const auto& [name, count] : board.counts) items += category_item(closed, name, count);
	//足したばかりの分類には、まだタスクが無い
	if (!closed.category.empty() && !board.counts.contains(closed.category)) items += category_item(closed, closed.category, 0);
	return html(R"(<details id="task-categories" class="side" open><summary>カテゴリ</summary><ul class="side-list">{}</ul>
<form class="task-new-category" method="post" action="/ui/tasks/categories/add" data-part="tasks"><input type="text" name="name" placeholder="新しいカテゴリ" aria-label="新しいカテゴリ" required><button class="ghost small">+ 追加</button></form></details>)", items);
}

Html goals_panel(const Board& board) {
	if (board.goals.empty()) return {};
	return html(R"(<section class="task-goals"><h3>🎯 目標</h3>{}</section>)", task_cards(board.place, board.goals));
}

Html cut_note(const Board& board) {
	if (!board.is_cut) return {};
	return html(R"(<p class="muted">多いので、{} 件までを出しています。</p>)", kMostTasks);
}

}

Html board_view(const Board& board) {
	const std::string_view now_title = board.place.shows_done ? "期日が今日まで" : "今日が期限 / 期限切れ";
	return html(R"(<div id="tasks">{}{}<div class="with-side">{}<div class="main task-columns">
<section><h3>{}</h3>{}</section><section><h3>{}</h3>{}</section></div></div>{}
<div id="task-drop" class="task-drop" aria-hidden="true">ここに落とすと、済みになります</div></div>)",
		top_bar(board.place), goals_panel(board), category_side(board), now_title, task_cards(board.place, board.due_now),
		board.place.shows_done ? "期日がその先" : "未来のタスク", task_cards(board.place, board.later), cut_note(board));
}

}
