// Domain: task-management
#include "tasks/journal.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <stdexcept>
#include <utility>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::tasks {

using portus::Json;

namespace {

constexpr std::array<const char*, 6> kNotedFields = { "title", "details", "status", "due_at", "share_actio", "kind" };

struct Entry {
	std::string line;		//日記のメモ
	std::string kind;		//活動の記録の種類
	std::optional<Json> metadata;
};

bool is_goal(const Json& task) {
	return task.at("kind").as_string() == "goal";
}

const char* noun_of(const Json& task) {
	return is_goal(task) ? "目標" : "タスク";
}

std::string kind_of(const Json& task, const char* what) {
	return std::string(is_goal(task) ? "goal_" : "task_") + what;
}

std::string deadline_note(const Json& task, const char* label) {
	return js::truthy(task.at("due_at")) ? " (" + std::string(label) + ": " + js::to_string(task.at("due_at")) + ")" : "";
}

void write(const JournalDeps& deps, const Json& task, Entry entry, std::int64_t now_ms) {
	deps.database.with([&](db::Database& db) {
		deps.note_in_diary(db, entry.line, now_ms);
		deps.record(db, {
			.kind = std::move(entry.kind), .occurred_at = js::iso_string(static_cast<double>(now_ms)), .source = std::nullopt, .ref_id = std::nullopt,
			.content = task.at("title").as_string(), .metadata = std::move(entry.metadata),
		});
	});
}

std::optional<Entry> entry_of_change(const Json& before, const Json& after, const Json& patch) {
	const std::string& title = after.at("title").as_string();
	if (before.at("status").as_string() != "done" && after.at("status").as_string() == "done") {
		return Entry{ std::string(noun_of(after)) + "完了: " + title, kind_of(after, "done"), std::nullopt };
	}
	const bool is_noted = std::ranges::any_of(kNotedFields, [&](const char* key) { return patch.find(key) != nullptr; });
	const std::string& creator = before.at("creator_type").as_string();
	const bool is_by_human = creator == "human" || (creator == "ai" && after.at("creator_type").as_string() == "human");
	if (!is_noted || !is_by_human) return std::nullopt;
	std::optional<Json> metadata;
	if (js::truthy(patch.at("status"))) metadata = Json::object({ { "status", after.at("status") } });
	return Entry{ std::string(noun_of(after)) + "更新: " + title + deadline_note(after, "期日"), kind_of(after, "updated"), std::move(metadata) };
}

}

Json create_task(const JournalDeps& deps, const Json& input, std::int64_t now_ms) {
	if (input.at("title").as_string().empty()) throw std::invalid_argument("task title is required");
	Json created = deps.tasks.find(deps.tasks.insert(input));
	if (created.is_null()) throw std::runtime_error("failed to read inserted task");
	std::optional<Json> metadata;
	if (js::truthy(created.at("due_at"))) metadata = Json::object({ { "due_at", created.at("due_at") } });
	write(deps, created, { std::string(noun_of(created)) + "発行: " + created.at("title").as_string() + deadline_note(created, "期限"), kind_of(created, "created"), std::move(metadata) }, now_ms);
	return created;
}

Json change_task(const JournalDeps& deps, double id, const Json& changes, std::int64_t now_ms) {
	const Json before = deps.tasks.find(id);
	if (before.is_null()) return before;
	Json patch = changes;
	const Json* due_at = patch.find("due_at");
	if (before.at("creator_type").as_string() == "ai" && due_at && *due_at != before.at("due_at")) patch.set("creator_type", "human");
	deps.tasks.update(id, patch);

	Json after = deps.tasks.find(id);
	if (after.is_null()) throw std::runtime_error("task disappeared after update");
	if (std::optional<Entry> entry = entry_of_change(before, after, patch)) write(deps, after, std::move(*entry), now_ms);
	return after;
}

}
