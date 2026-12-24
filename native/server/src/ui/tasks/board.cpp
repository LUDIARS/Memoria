// Domain: web-frontend
#include "ui/tasks/board.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

#include <portus/util.hpp>

#include "ui/address.hpp"
#include "ui/form.hpp"
#include "ui/format.hpp"
#include "ui/tasks/task_due.hpp"

namespace memoria::server::ui::task_screen {

using portus::Json;

namespace {

Json tasks_with(const Visit& visit, std::string_view status) {
	return visit.get(address("/api/tasks", { { "kind", "all" }, { "status", status }, { "limit", std::to_string(kMostTasks) } })).at("items");
}

bool is_wanted(const BoardPlace& place, const Json& task) {
	if (is_done(task) != place.shows_done) return false;
	const std::vector<std::string> names = categories_of(task);
	if (place.is_uncategorized) return names.empty();
	return place.category.empty() || std::ranges::find(names, place.category) != names.end();
}

void add_choice(std::vector<std::string>& choices, const Json& name) {
	if (const std::string& text = name.as_string(); !text.empty() && std::ranges::find(choices, text) == choices.end()) choices.push_back(text);
}

void count(Board& board, const Json& task) {
	if (is_done(task)) return;
	board.unfinished += 1;
	const std::vector<std::string> names = categories_of(task);
	if (names.empty()) board.uncategorized += 1;
	for (const std::string& name : names) board.counts[name] += 1;
}

void place_task(Board& board, const Json& task, std::int64_t now_ms) {
	if (plain(task.at("id")) == board.place.opened) board.opened = task;
	if (!is_wanted(board.place, task)) return;
	if (is_goal(task)) board.goals.push_back(task);
	else if (is_after_today(task.at("due_at").as_string(), now_ms)) board.later.push_back(task);
	else board.due_now.push_back(task);
}

}

std::vector<std::string> categories_of(const Json& task) {
	std::vector<std::string> names;
	const Json list = comma_list(task.at("category").as_string());
	for (const Json& name : list.items()) add_choice(names, name);
	return names;
}

bool is_goal(const Json& task) {
	return task.at("kind").as_string() == "goal";
}

bool is_done(const Json& task) {
	return task.at("status").as_string() == "done";
}

Board read_board(const Visit& visit, BoardPlace place) {
	Board board;
	board.place = std::move(place);
	const Json all = tasks_with(visit, "");
	for (const Json& task : all.items()) count(board, task);
	//全部の並びでは済みのものが後ろになり、上限で切れるので、見るときは済みだけを読む
	const Json shown = board.place.shows_done ? tasks_with(visit, "done") : all;
	const std::int64_t now = portus::now_ms();
	for (const Json& task : shown.items()) place_task(board, task, now);
	board.is_cut = shown.items().size() >= static_cast<std::size_t>(kMostTasks);

	const Json known = visit.get("/api/tasks/categories");
	for (const Json& name : known.at("items").items()) add_choice(board.category_choices, name);
	for (const Json& name : known.at("suggestions").at("repos").items()) add_choice(board.category_choices, name);
	return board;
}

}
