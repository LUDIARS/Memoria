// Domain: web-frontend
#include "ui/tasks/screens.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/tasks/board.hpp"
#include "ui/tasks/board_place.hpp"
#include "ui/tasks/board_view.hpp"
#include "ui/tasks/editor_view.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using task_screen::Board;
using task_screen::BoardPlace;

constexpr const char* kTasksApi = "/api/tasks";

Reply show_page(const Visit& visit, const Html& body, const Html& detail = {}) {
	return visit.show({ .tab = "tasks", .body = body, .detail = detail, .styles = { "tasks.css" }, .scripts = { "tasks.js" } });
}

//Actio の返事を待つ間も、画面は先に出す
Reply show_front(Visit& visit) {
	return show_page(visit, html(R"(<div id="tasks" data-load="{}"><p class="pulse muted">タスクを読み込んでいます…</p></div>)", BoardPlace::read(visit).address()));
}

Reply show_board(Visit& visit) {
	const Board board = task_screen::read_board(visit, BoardPlace::read(visit));
	return show_page(visit, board_view(board), editor_view(board));
}

Reply return_to(const Visit& visit, const BoardPlace& place, const std::string& notice) {
	return visit.go(place.address(), notice);
}

std::string api_of(const Visit& visit) {
	return std::string(kTasksApi) + "/" + path_part(visit.variable("id"));
}

Json edited(const Form& form) {
	std::string title = form.trimmed("title");
	if (title.empty()) throw std::invalid_argument("タスク内容を入力してください");
	return Json::object({
		{ "title", std::move(title) }, { "details", form.trimmed("details") }, { "status", form.text("status") },
		{ "kind", form.text("kind") }, { "category", form.text_or_null("category") },
	});
}

Reply add(Visit& visit) {
	Json task = edited(visit.form());
	task.set("due_at", visit.form().text_or_null("due_at"));
	task.set("creator_type", "human");
	visit.send("POST", kTasksApi, task);
	return return_to(visit, BoardPlace::read_opened(visit).with_opened(""), "追加しました");
}

Reply save(Visit& visit) {
	const Form& form = visit.form();
	Json task = edited(form);
	//触っていない期日は送らない。日だけの期日や秒のある期日が、欄の形に合わせて変わってしまうため
	if (form.text("due_at") != form.text("shown_due_at")) task.set("due_at", form.text_or_null("due_at"));
	visit.send("PATCH", api_of(visit), task);
	return return_to(visit, BoardPlace::read_opened(visit).with_opened(""), "保存しました");
}

Reply finish(Visit& visit) {
	visit.send("PATCH", api_of(visit), Json::object({ { "status", "done" } }));
	const BoardPlace place = BoardPlace::read_opened(visit);
	return return_to(visit, place.opened == visit.variable("id") ? place.with_opened("") : place, "済みにしました");
}

Reply share(Visit& visit) {
	const Json shared = visit.send("POST", api_of(visit) + "/share/actio");
	return return_to(visit, BoardPlace::read_opened(visit), shared.at("already_in_actio").as_bool() ? "もう Actio にあります" : "Actio にシェアしました");
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return return_to(visit, BoardPlace::read_opened(visit).with_opened(""), "削除しました");
}

Reply add_category(Visit& visit) {
	const std::string name = visit.form().trimmed("name");
	if (name.empty()) throw std::invalid_argument("カテゴリの名前を入力してください");
	visit.send("POST", std::string(kTasksApi) + "/categories", Json::object({ { "name", name } }));
	return return_to(visit, BoardPlace::read_opened(visit).with_category(name), "カテゴリを追加しました");
}

Reply remove_category(Visit& visit) {
	const std::string name = visit.form().text("name");
	visit.send("DELETE", std::string(kTasksApi) + "/categories/" + path_part(name));
	BoardPlace place = BoardPlace::read_opened(visit);
	if (place.category == name) place = place.with_category("");
	return return_to(visit, place, "カテゴリを一覧から外しました");
}

}

void add_task_screens(Screens& screens) {
	screens.show(task_screen::kFront, show_front);
	screens.show(task_screen::kBoard, show_board);
	screens.act("/ui/tasks/add", add);
	screens.act("/ui/tasks/categories/add", add_category);
	screens.act("/ui/tasks/categories/remove", remove_category);
	screens.act("/ui/tasks/{id}/save", save);
	screens.act("/ui/tasks/{id}/done", finish);
	screens.act("/ui/tasks/{id}/share", share);
	screens.act("/ui/tasks/{id}/delete", erase);
}

}
