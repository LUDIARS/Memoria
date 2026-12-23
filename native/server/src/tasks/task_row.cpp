#include "tasks/task_row.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>

#include <portus/text.hpp>
#include <portus/util.hpp>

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
	if (id <= 0 || id > kMaxSafeInteger) throw std::runtime_error("Invalid legacy task ID");
	return static_cast<std::int64_t>(id);
}

const char* status_of(const std::string& status) {
	if (status == "open") return "todo";
	if (status == "in_progress" || status == "blocked") return "doing";
	if (status == "done" || status == "cancelled") return "done";
	throw std::runtime_error("Unknown Actio task status");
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
	if (!value.is_string()) throw std::runtime_error("Invalid Actio task response");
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

//ICU の並び: 記号 → 数字 → 英字。文字コードの順だと ':' が数字より後ろになる
std::size_t letter_rank(char c) {
	constexpr std::string_view kOrder = " _-,;:!?.'\"()[]{}@*/\\&#%`^+<=>|~$0123456789abcdefghijklmnopqrstuvwxyz";
	const auto lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	const std::size_t at = kOrder.find(lower);
	return at == std::string_view::npos ? kOrder.size() + static_cast<unsigned char>(c) : at;
}

}

int compare_date_text(std::string_view a, std::string_view b) {
	const std::size_t shared = std::min(a.size(), b.size());
	for (std::size_t i = 0; i < shared; ++i) {
		const std::size_t rank_a = letter_rank(a[i]);
		const std::size_t rank_b = letter_rank(b[i]);
		if (rank_a != rank_b) return rank_a < rank_b ? -1 : 1;
	}
	if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
	//ほかが同じなら、小文字が先
	const auto [first, second] = std::ranges::mismatch(a, b);
	if (first == a.end()) return 0;
	return std::islower(static_cast<unsigned char>(*first)) != 0 ? -1 : 1;
}

bool has_old_id(const Json& task) {
	return old_id_digits(task).has_value();
}

Json to_row(db::Database& db, const Json& task) {
	if (!task.at("id").is_string() || !task.at("title").is_string()) throw std::runtime_error("Invalid Actio task response");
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
