// Domain: memo-and-diary
#include "diary/calendar.hpp"

#include <charconv>
#include <chrono>
#include <cstdio>

namespace memoria::server::diary {

namespace {

namespace chrono = std::chrono;

int number_at(std::string_view text, std::size_t at, std::size_t length) {
	int value = 0;
	const std::string_view digits = text.substr(at, length);
	std::from_chars(digits.data(), digits.data() + digits.size(), value);
	return value;
}

std::string date_text(const chrono::year_month_day& date) {
	char text[48];
	std::snprintf(text, sizeof text, "%d-%02u-%02u", static_cast<int>(date.year()), static_cast<unsigned>(date.month()), static_cast<unsigned>(date.day()));
	return text;
}

std::optional<chrono::sys_days> parse_date(std::string_view date) {
	const int year = number_at(date, 0, 4);
	const int month = number_at(date, 5, 2);
	const int day = number_at(date, 8, 2);
	if (month < 1 || month > 12 || day < 1 || day > 31) return std::nullopt;
	return chrono::sys_days(chrono::year(year) / month / 1) + chrono::days(day - 1);
}

}

DateRange month_range(std::string_view month) {
	//new Date(y, m, 0) は、99 年までを 1900 年代として数える
	const int year = number_at(month, 0, 4);
	const chrono::year_month_day first = chrono::year(year < 100 ? year + 1900 : year) / 1 / 1;
	const chrono::year_month next = chrono::year_month(first.year(), first.month()) + chrono::months(number_at(month, 5, 2));
	const chrono::year_month_day last{ chrono::sys_days(next / 1) - chrono::days(1) };
	char day[16];
	std::snprintf(day, sizeof day, "-%02u", static_cast<unsigned>(last.day()));
	return { std::string(month) + "-01", std::string(month) + day };
}

Week week_of(std::string_view date) {
	const std::optional<chrono::sys_days> day = parse_date(date);
	if (!day) return { .range = { "NaN-NaN-NaN", "NaN-NaN-NaN" }, .month = "NaN-NaN", .week_in_month = {} };
	const chrono::sys_days monday = *day - (chrono::weekday(*day) - chrono::Monday);
	const chrono::year_month_day start{ monday };
	const chrono::sys_days first_of_month{ start.year() / start.month() / 1 };
	const chrono::sys_days first_monday = first_of_month + (chrono::Monday - chrono::weekday(first_of_month));
	const std::string start_text = date_text(start);
	return {
		.range = { start_text, date_text(chrono::year_month_day(monday + chrono::days(6))) },
		.month = start_text.substr(0, start_text.size() - 3),
		.week_in_month = (monday - first_monday).count() / 7 + 1,
	};
}

}
