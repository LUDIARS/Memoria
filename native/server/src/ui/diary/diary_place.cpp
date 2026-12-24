// Domain: web-frontend
#include "ui/diary/diary_place.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string_view>
#include <utility>

#include "ui/address.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui::diary_screen {

namespace {

constexpr std::size_t kMonthLength = 7;		//2026-03
constexpr int kLastYear = 9998;				//次の月も 4 桁で書ける年まで

std::optional<int> number_in(std::string_view text) {
	int value = 0;
	const char* const end = text.data() + text.size();
	const auto [stopped, error] = std::from_chars(text.data(), end, value);
	return error == std::errc{} && stopped == end ? std::optional(value) : std::nullopt;
}

std::optional<std::chrono::year_month> parse_month(std::string_view text) {
	if (text.size() != kMonthLength || text[4] != '-') return std::nullopt;
	const std::optional<int> year = number_in(text.substr(0, 4));
	const std::optional<int> month = number_in(text.substr(5));
	if (!year || !month || *year < 1 || *year > kLastYear || *month < 1 || *month > 12) return std::nullopt;
	return std::chrono::year_month{ std::chrono::year(*year), std::chrono::month(static_cast<unsigned>(*month)) };
}

std::string month_text(const std::chrono::year_month& month) {
	std::array<char, 32> text{};
	std::snprintf(text.data(), text.size(), "%04d-%02u", static_cast<int>(month.year()), static_cast<unsigned>(month.month()));
	return text.data();
}

//日付の、月まで。読めなければ今月
std::string month_of(const std::string& date) {
	const std::string month = date.substr(0, kMonthLength);
	return parse_month(month) ? month : today().substr(0, kMonthLength);
}

}

DiaryPlace DiaryPlace::read(const Visit& visit) {
	DiaryPlace place{ .month = visit.query("month"), .day = visit.query("date"), .week = visit.query("week") };
	if (!place.day.empty()) place.week.clear();
	if (!parse_month(place.month)) place.month = month_of(place.day.empty() ? place.week : place.day);
	return place;
}

DiaryPlace DiaryPlace::of_day(const std::string& date) {
	return { .month = month_of(date), .day = date, .week = {} };
}

DiaryPlace DiaryPlace::of_week(const std::string& monday) {
	return { .month = month_of(monday), .day = {}, .week = monday };
}

std::string DiaryPlace::address(const char* path) const {
	return ui::address(path, { { "month", month }, { "date", day }, { "week", week } });
}

DiaryPlace DiaryPlace::with_month(std::string other) const {
	return { .month = std::move(other), .day = day, .week = week };
}

DiaryPlace DiaryPlace::with_day(std::string date) const {
	return { .month = month, .day = std::move(date), .week = {} };
}

DiaryPlace DiaryPlace::with_week(std::string monday) const {
	return { .month = month, .day = {}, .week = std::move(monday) };
}

DiaryPlace DiaryPlace::closed() const {
	return { .month = month, .day = {}, .week = {} };
}

MonthDays MonthDays::of(const std::string& text) {
	constexpr int kDaysPerWeek = 7;
	const std::chrono::year_month month = parse_month(text).value_or(std::chrono::year_month{ std::chrono::year(2026), std::chrono::January });
	const std::string first = month_text(month) + "-01";
	const auto weekday = static_cast<int>(std::chrono::weekday(std::chrono::sys_days(month / 1)).c_encoding());
	const auto day_count = static_cast<int>(static_cast<unsigned>((month / std::chrono::last).day()));
	MonthDays out{
		.year = static_cast<int>(month.year()), .number = static_cast<int>(static_cast<unsigned>(month.month())), .first_weekday = weekday, .day_count = day_count,
		.previous = month_text(month - std::chrono::months(1)), .next = month_text(month + std::chrono::months(1)), .mondays = {},
	};
	//1 日の週の月曜は、日曜始まりの番号で 6 日前から当日まで
	for (int offset = -((weekday + kDaysPerWeek - 1) % kDaysPerWeek); offset < day_count; offset += kDaysPerWeek) out.mondays.push_back(shifted_day(first, offset));
	return out;
}

}
