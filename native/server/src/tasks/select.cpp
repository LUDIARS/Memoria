#include "tasks/select.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <string_view>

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
	const auto is_wanted = [&](std::string_view name) { return !name.empty() && std::ranges::find(wanted, name) != wanted.end(); };
	const std::string& names = task.at("category").as_string();		//コンマ区切り
	for (std::size_t start = 0;;) {
		const std::size_t end = names.find(',', start);
		if (is_wanted(portus::ecma_trim(std::string_view(names).substr(start, end - start)))) return true;
		if (end == std::string::npos) return false;
		start = end + 1;
	}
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
