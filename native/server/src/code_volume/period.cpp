// Domain: code-volume
#include "code_volume/period.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <stdexcept>

#include <portus/text.hpp>

#include "js/date_parse.hpp"

namespace memoria::server::code_volume {

namespace {

using std::chrono::sys_days;

constexpr std::int64_t kJstOffsetMs = 9 * 60 * 60 * 1000;
constexpr std::chrono::days kSpan{ 7 };
constexpr std::size_t kMonthSize = 7;		//"2026-01"
constexpr std::size_t kDateSize = 10;

std::chrono::year_month parse_month(std::string_view written) {
	const std::string_view text = portus::ecma_trim(written);
	const auto digit = [&](std::size_t at) { return text[at] >= '0' && text[at] <= '9' ? text[at] - '0' : -1; };
	bool is_valid = text.size() == kMonthSize && text[4] == '-';
	for (const std::size_t at : { 0, 1, 2, 3, 5, 6 }) is_valid = is_valid && digit(at) >= 0;
	const int month = is_valid ? digit(5) * 10 + digit(6) : 0;
	if (month < 1 || month > 12) throw std::invalid_argument("invalid month: " + std::string(written) + " (YYYY-MM)");
	return std::chrono::year(digit(0) * 1000 + digit(1) * 100 + digit(2) * 10 + digit(3)) / month;
}

std::string text_of(sys_days day) {
	const auto epoch_ms = std::chrono::duration_cast<std::chrono::milliseconds>(day.time_since_epoch()).count();
	return js::iso_string(static_cast<double>(epoch_ms)).substr(0, kDateSize);
}

std::vector<DateRange> split(sys_days first, sys_days last, std::chrono::days span) {
	std::vector<DateRange> out;
	for (sys_days day = first; day <= last; day += span) out.push_back({ text_of(day), text_of(std::min(day + span - std::chrono::days(1), last)) });
	return out;
}

sys_days day_of(const std::string& date) {
	return std::chrono::floor<std::chrono::days>(std::chrono::sys_time<std::chrono::milliseconds>(std::chrono::milliseconds(js::parse_date(date).value_or(0))));
}

}

void check_month(std::string_view month) {
	(void)parse_month(month);
}

int days_in_month(std::string_view month) {
	return static_cast<int>(static_cast<unsigned>((parse_month(month) / std::chrono::last).day()));
}

std::string month_of(std::string_view time) {
	const std::optional<std::int64_t> at = js::parse_date(time);
	if (!at) throw std::invalid_argument("invalid date: " + std::string(time));
	return js::iso_string(static_cast<double>(*at + kJstOffsetMs)).substr(0, kMonthSize);
}

std::vector<DateRange> search_ranges(std::string_view month) {
	const std::chrono::year_month target = parse_month(month);
	return split(sys_days(target / 1) - std::chrono::days(1), sys_days((target + std::chrono::months(1)) / 1), kSpan);
}

std::vector<DateRange> split_by_day(const DateRange& range) {
	return split(day_of(range.from), day_of(range.to), std::chrono::days(1));
}

}
