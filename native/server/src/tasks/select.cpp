// Domain: task-management
#include "tasks/select.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::tasks {

using portus::Json;

namespace {

constexpr double kActiveLimit = 500;		//「これから」と「進行中」のそれぞれ

//期日が無い・空・読めないときは nullopt。UTC の時刻も、この PC の時間帯の時刻も来る
std::optional<std::int64_t> due_ms(const Json& task) {
	const Json& due_at = task.at("due_at");
	return js::truthy(due_at) ? js::parse_date(due_at.as_string()) : std::nullopt;
}

bool has_category(const Json& task, const std::vector<std::string>& wanted) {
	return std::ranges::any_of(category_names(task), [&](const std::string& name) { return std::ranges::find(wanted, name) != wanted.end(); });
}

}

Filter filter_from(const Json& value) {
	Filter filter;
	std::vector<std::string> names;
	const Json& given = value.at("categories");
	if (given.is_array()) {
		for (const Json& name : given.items()) {
			if (const std::string_view trimmed = portus::ecma_trim(name.as_string()); !trimmed.empty()) names.emplace_back(trimmed);
		}
	}
	if (!names.empty()) filter.categories = std::move(names);
	if (value.at("deadline").as_string() == "all") filter.deadline = Deadline::any;
	return filter;
}

Json to_json(const Filter& filter) {
	Json categories = Json::array();
	for (const std::string& name : filter.categories) categories.push_back(name);
	return Json::object({ { "categories", std::move(categories) }, { "deadline", filter.deadline == Deadline::any ? "all" : "due_today_or_overdue" } });
}

std::vector<std::string> category_names(const Json& task) {
	const std::string_view names = task.at("category").as_string();
	std::vector<std::string> out;
	for (std::size_t start = 0; start <= names.size();) {
		const std::size_t end = std::min(names.find(',', start), names.size());
		if (const std::string_view name = portus::ecma_trim(names.substr(start, end - start)); !name.empty()) out.emplace_back(name);
		start = end + 1;
	}
	return out;
}

bool matches(const Json& task, const Filter& filter, std::int64_t now_ms) {
	const bool is_any_category = filter.categories.empty() || std::ranges::find(filter.categories, "all") != filter.categories.end();
	if (!is_any_category && !has_category(task, filter.categories)) return false;
	if (filter.deadline == Deadline::any) return true;
	const std::optional<std::int64_t> due = due_ms(task);
	return due && (*due <= now_ms || js::local_date(*due) == js::local_date(now_ms));
}

std::vector<Json> select_active(const ActioTasks& tasks, const Filter& filter, std::int64_t now_ms) {
	std::vector<Json> found = tasks.unfinished(kActiveLimit);
	std::erase_if(found, [&](const Json& task) { return !matches(task, filter, now_ms); });
	std::ranges::stable_sort(found, {}, [](const Json& task) { return due_ms(task).value_or(std::numeric_limits<std::int64_t>::max()); });
	return found;
}

}
