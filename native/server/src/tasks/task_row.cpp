// Domain: task-management
#include "tasks/task_row.hpp"

#include <algorithm>
#include <optional>
#include <string>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/plain_order.hpp"
#include "tasks/actio_client.hpp"
#include "tasks/task_ids.hpp"

namespace memoria::server::tasks {

using portus::Json;

namespace {

constexpr std::string_view kOldIdPrefix = "memoria:";
constexpr double kMaxSafeInteger = 9007199254740991.0;
constexpr const char* kNoDeadline = "9999-12-31";

//pluginRef の "memoria:12" の数字の所
std::optional<std::string_view> old_id_digits(const Json& task) {
	if (task.at("pluginId").as_string() != "memoria") return std::nullopt;
	std::string_view ref = task.at("pluginRef").as_string();
	if (!portus::starts_with(ref, kOldIdPrefix)) return std::nullopt;
	ref.remove_prefix(kOldIdPrefix.size());
	const bool is_number = !ref.empty() && std::ranges::all_of(ref, [](char c) { return c >= '0' && c <= '9'; });
	return is_number ? std::optional(ref) : std::nullopt;
}

std::optional<std::int64_t> old_id_of(const Json& task) {
	const std::optional<std::string_view> digits = old_id_digits(task);
	if (!digits) return std::nullopt;
	const double id = portus::js_number(*digits).value_or(0);
	if (id <= 0 || id > kMaxSafeInteger) throw ActioFailure("Invalid legacy task ID", kUnreadable);
	return static_cast<std::int64_t>(id);
}

const char* status_of(const std::string& status) {
	if (status == "open") return "todo";
	if (status == "in_progress" || status == "blocked") return "doing";
	if (status == "done" || status == "cancelled") return "done";
	throw ActioFailure("Unknown Actio task status", kUnreadable);
}

//無い項目はキーごと出さない (JSON.stringify が undefined を落とすのと同じ)
void copy_field(Json& row, const char* name, const Json& task, const char* source) {
	if (const Json* value = task.find(source)) row.set(name, *value);
}

int rank_of(const Json& row) {
	const std::string& status = row.at("status").as_string();
	return status == "todo" ? 0 : status == "doing" ? 1 : 2;
}

const std::string& text_of(const Json& value) {
	if (!value.is_string()) throw ActioFailure("Invalid Actio task response", kUnreadable);
	return value.as_string();
}

std::string deadline_of(const Json& row) {
	const Json& value = row.at("due_at");
	return value.is_null() ? kNoDeadline : text_of(value);
}

bool comes_before(const Json& a, const Json& b) {
	if (rank_of(a) != rank_of(b)) return rank_of(a) < rank_of(b);
	if (const int order = compare_date_text(deadline_of(a), deadline_of(b)); order != 0) return order < 0;
	if (const int order = compare_date_text(text_of(b.at("created_at")), text_of(a.at("created_at"))); order != 0) return order < 0;
	return a.at("id").as_number() < b.at("id").as_number();
}

}

int compare_date_text(std::string_view a, std::string_view b) {
	return js::compare_plain_text(a, b);
}

bool has_old_id(const Json& task) {
	return old_id_digits(task).has_value();
}

Json to_row(db::Database& db, const Json& task) {
	if (!task.at("id").is_string() || !task.at("title").is_string()) throw ActioFailure("Invalid Actio task response", kUnreadable);
	const char* status = status_of(task.at("status").as_string());
	const std::int64_t id = local_id(db, task.at("id").as_string(), old_id_of(task));
	Json row = Json::object({ { "id", id }, { "title", task.at("title") } });
	copy_field(row, "details", task, "description");
	row.set("status", status);
	copy_field(row, "kind", task, "kind");
	copy_field(row, "creator_type", task, "creatorType");
	copy_field(row, "due_at", task, "deadline");
	copy_field(row, "category", task, "category");
	const Json& original_created_at = task.at("pluginPayload").at("memoria").at("created_at");
	if (original_created_at.is_null()) copy_field(row, "created_at", task, "createdAt");
	else row.set("created_at", original_created_at);
	copy_field(row, "updated_at", task, "updatedAt");
	row.set("share_actio", 1);
	copy_field(row, "shared_at", task, "createdAt");
	row.set("shared_origin", "actio");
	return row;
}

void sort_rows(std::vector<Json>& rows) {
	std::ranges::stable_sort(rows, comes_before);
}

}
