// Domain: web-frontend
#include "ui/tasks/task_due.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <optional>

#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui::task_screen {

namespace {

constexpr std::size_t kDayLength = 10;		//2026-01-05
constexpr int kSaturday = 6;

bool is_day_only(std::string_view due) {
	return due.size() == kDayLength && js::parse_date(due).has_value();
}

//日だけのものは、Date.parse では UTC の 0 時になり、時間帯によって前の日になる。文字のまま使う
std::optional<std::string> day_of(std::string_view due) {
	if (is_day_only(due)) return std::string(due);
	const std::optional<std::int64_t> at = js::parse_date(due);
	return at ? std::optional(js::local_date(*at)) : std::nullopt;
}

std::string clock_of(std::int64_t at) {
	const js::LocalTime time = js::local_time(at);
	std::array<char, 32> text{};
	std::snprintf(text.data(), text.size(), "%02d:%02d", time.hour, time.minute);
	return text.data();
}

}

std::string due_text(std::string_view due) {
	if (due.empty()) return "期日未設定";
	const std::optional<std::string> day = day_of(due);
	if (!day) return std::string(due);
	return calendar_day(*day) + (is_day_only(due) ? "" : " " + clock_of(*js::parse_date(due)));
}

bool is_after_today(std::string_view due, std::int64_t now_ms) {
	const std::optional<std::string> day = day_of(due);
	return day && *day > js::local_date(now_ms);
}

bool is_past(std::string_view due, std::int64_t now_ms) {
	if (is_day_only(due)) return due < js::local_date(now_ms);
	const std::optional<std::int64_t> at = js::parse_date(due);
	return at && *at < now_ms;
}

std::string due_field(std::string_view due) {
	const std::optional<std::string> day = day_of(due);
	if (!day) return "";
	return *day + "T" + (is_day_only(due) ? "00:00" : clock_of(*js::parse_date(due)));
}

std::string end_of_day(int days) {
	return shifted_day(today(), days) + "T23:59";
}

int days_to_saturday(std::int64_t now_ms) {
	return kSaturday - js::local_time(now_ms).weekday;
}

}
