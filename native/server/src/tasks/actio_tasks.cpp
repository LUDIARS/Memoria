// Domain: task-management
#include "tasks/actio_tasks.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <unordered_set>

#include <portus/id.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "tasks/task_ids.hpp"
#include "tasks/task_row.hpp"

namespace memoria::server::tasks {

using portus::Json;

namespace {

constexpr const char* kPath = "/api/tasks";
constexpr const char* kCategoriesPath = "/api/tasks/categories";
constexpr std::array<std::string_view, 7> kOwnedFields = { "title", "details", "status", "kind", "creator_type", "due_at", "category" };
constexpr int kNotFound = 404;
constexpr const char* kPageOptions = "&limit=500&include=description";		//Actio の 1 ページの上限。本文は頼まないと付かない
constexpr int kMaxPages = 200;

std::string path_of(const std::string& actio_id) {
	return std::string(kPath) + "/" + portus::percent_encode_component(actio_id);
}

//slice の引数 1 つ分。NaN は 0
std::size_t slice_index(double value, std::size_t size) {
	if (std::isnan(value)) return 0;
	return static_cast<std::size_t>(std::clamp(std::trunc(value), 0.0, static_cast<double>(size)));
}

double at_least_zero(double value) {
	return std::isnan(value) ? value : std::max(0.0, value);
}

std::string known_or_throw(const std::optional<std::string>& actio_id, double id) {
	if (!actio_id) throw std::runtime_error("Task " + js::to_string(Json(id)) + " not found in Actio");
	return *actio_id;
}

}

Json ActioTasks::ask(const std::string& path, const std::string& method, const std::optional<Json>& body) const {
	//手元の表を使っていた頃の設定のまま、黙って Actio を書き換えない
	if (backend_name() != "actio") throw ActioFailure("Unknown MEMORIA_TASK_BACKEND: " + backend_name(), "タスクの置き場所の設定 (MEMORIA_TASK_BACKEND) が正しくありません");
	return actio_.request(path, method, body);
}

std::vector<Json> ActioTasks::read_pages(const std::string& path) const {
	std::vector<Json> tasks;
	std::unordered_set<std::string> seen;		//読んでいる間に並びが動くと、同じタスクが次のページにも出る
	std::string cursor;
	for (int page = 0; page < kMaxPages; ++page) {
		const Json answer = ask(path + kPageOptions + (cursor.empty() ? "" : "&cursor=" + portus::percent_encode_component(cursor)));
		if (!answer.at("tasks").is_array()) throw ActioFailure("Invalid Actio task list response", kUnreadable);
		for (const Json& task : answer.at("tasks").items()) {
			if (const std::string& id = task.at("id").as_string(); id.empty() || seen.insert(id).second) tasks.push_back(task);
		}
		cursor = answer.at("nextCursor").as_string();
		if (cursor.empty()) return tasks;
	}
	throw ActioFailure("Actio task list does not end", kUnreadable);
}

std::vector<Json> ActioTasks::list(const ListOptions& options) const {
	const std::vector<Json> found = read_pages(std::string(kPath) + "?kind=" + options.kind + "&scope=owned" + (options.status ? "&status=" + *options.status : ""));
	std::vector<Json> rows = database_.with([&](db::Database& db) {
		//移してきたタスクの番号を、先に取っておく (新しいタスクに同じ番号を振らないため)
		for (const Json& task : found) {
			if (has_old_id(task)) (void)to_row(db, task);
		}
		std::vector<Json> out;
		out.reserve(found.size());
		for (const Json& task : found) out.push_back(to_row(db, task));
		return out;
	});
	sort_rows(rows);
	const double offset = at_least_zero(options.offset);
	const std::size_t begin = slice_index(offset, rows.size());
	const std::size_t end = std::max(begin, slice_index(offset + at_least_zero(options.limit), rows.size()));
	return { std::make_move_iterator(rows.begin() + static_cast<std::ptrdiff_t>(begin)), std::make_move_iterator(rows.begin() + static_cast<std::ptrdiff_t>(end)) };
}

std::vector<Json> ActioTasks::unfinished(double limit) const {
	std::vector<Json> rows = list({ .status = "todo", .limit = limit });
	std::ranges::move(list({ .status = "doing", .limit = limit }), std::back_inserter(rows));
	return rows;
}

std::optional<std::string> ActioTasks::resolve(double id) const {
	const auto look_up = [&] { return database_.with([&](db::Database& db) { return remote_id(db, id); }); };
	if (std::optional<std::string> known = look_up()) return known;
	(void)list({ .kind = "all", .limit = kNoLimit });
	return look_up();
}

Json ActioTasks::find(double id) const {
	const std::optional<std::string> actio_id = resolve(id);
	if (!actio_id) return Json();
	try {
		const Json answer = ask(path_of(*actio_id));
		return database_.with([&](db::Database& db) { return to_row(db, answer.at("task")); });
	} catch (const ActioError& error) {
		if (error.status() == kNotFound) return Json();
		throw;
	}
}

Json ActioTasks::insert(const Json& input) const {
	Json body = input;
	body.set("source", "memoria-import");
	const Json& request_key = input.at("source_ref");
	body.set("sourceRef", request_key.is_null() ? Json("request:" + portus::uuidv4()) : request_key);
	body.set("pluginId", "memoria");
	const Json answer = ask(kPath, "POST", body);
	return database_.with([&](db::Database& db) { return to_row(db, answer.at("task")); });
}

std::string ActioTasks::known_path(double id) const {
	return path_of(known_or_throw(resolve(id), id));
}

void ActioTasks::update(double id, const Json& patch) const {
	const std::string path = known_path(id);
	Json body = Json::object();
	for (const auto& [key, value] : patch.members()) {
		if (std::ranges::find(kOwnedFields, key) != kOwnedFields.end()) body.set(key, value);
	}
	if (!body.members().empty()) (void)ask(path, "PATCH", body);
}

void ActioTasks::remove(double id) const {
	(void)ask(known_path(id), "DELETE");
}

Json ActioTasks::categories() const {
	Json answer = ask(kCategoriesPath);
	if (!answer.at("items").is_array()) throw ActioFailure("Invalid Actio category response", kUnreadable);
	return answer.at("items");
}

void ActioTasks::add_category(const std::string& name) const {
	(void)ask(kCategoriesPath, "POST", Json::object({ { "name", name } }));
}

void ActioTasks::remove_category(const std::string& name) const {
	(void)ask(std::string(kCategoriesPath) + "/" + portus::percent_encode_component(name), "DELETE");
}

}
