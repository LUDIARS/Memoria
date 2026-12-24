// Domain: web-frontend
#include "ui/format.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>

#include <lapilli/js_math.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::ui {

using portus::Json;

namespace {

constexpr std::array<const char*, 7> kWeekdays = { "日", "月", "火", "水", "木", "金", "土" };
constexpr double kMaxTimeMs = 8.64e15;		//Date に収まる範囲

constexpr std::int64_t kMinuteMs = 60'000;
constexpr std::int64_t kHourMs = 60 * kMinuteMs;
constexpr std::int64_t kDayMs = 24 * kHourMs;
constexpr std::int64_t kMonthMs = 30 * kDayMs;
constexpr std::int64_t kYearMs = 12 * kMonthMs;

std::string two_digits(int value) {
	return (value < 10 ? "0" : "") + std::to_string(value);
}

std::string date_part(const js::LocalTime& at) {
	return std::to_string(at.year) + "/" + std::to_string(at.month) + "/" + std::to_string(at.day);
}

std::string date_time_part(const js::LocalTime& at) {
	return date_part(at) + " " + std::to_string(at.hour) + ":" + two_digits(at.minute) + ":" + two_digits(at.second);
}

//"2026-01-02 03:04:05" は UTC、T を含むものは Date.parse と同じ
std::optional<js::LocalTime> local_time_of(std::string_view text) {
	const std::optional<std::int64_t> at = text.contains('T') ? js::parse_date(text) : js::parse_utc(text);
	return at ? std::optional(js::local_time(*at)) : std::nullopt;
}

template <class Write>
std::string written_time(const Json& utc, const Write& write) {
	const std::string& text = utc.as_string();
	if (text.empty()) return std::string(kNothing);
	const std::optional<js::LocalTime> at = local_time_of(text);
	return at ? write(*at) : text;
}

std::optional<std::chrono::sys_days> parse_day(std::string_view date) {
	constexpr std::size_t kLength = 10;		//2026-01-02
	if (date.size() != kLength || date[4] != '-' || date[7] != '-') return std::nullopt;
	int year = 0;
	unsigned month = 0;
	unsigned day = 0;
	const auto read = [&](std::size_t from, std::size_t size, auto& out) {
		const char* const end = date.data() + from + size;
		const auto [stopped, error] = std::from_chars(date.data() + from, end, out);
		return error == std::errc{} && stopped == end;
	};
	if (!read(0, 4, year) || !read(5, 2, month) || !read(8, 2, day)) return std::nullopt;
	const std::chrono::year_month_day parts{ std::chrono::year(year), std::chrono::month(month), std::chrono::day(day) };
	return parts.ok() ? std::optional(std::chrono::sys_days(parts)) : std::nullopt;
}

}

std::string plain(const Json& value) {
	return value.is_null() ? "" : js::to_string(value);
}

std::string grouped(double value) {
	constexpr std::size_t kGroup = 3;
	std::string digits = fixed(std::abs(value), 0);
	for (std::size_t at = digits.size(); at > kGroup;) {
		at -= kGroup;
		digits.insert(at, ",");
	}
	return (value < 0 && digits != "0" ? "-" : "") + digits;
}

std::string fixed(double value, int digits) {
	if (!std::isfinite(value)) return std::string(kNothing);
	return lapilli::js_math::js_to_fixed(value, digits);		//printf は、ちょうど半分のとき偶数へ丸める (3.25 → "3.2")
}

std::string date_time(const Json& utc) {
	return written_time(utc, date_time_part);
}

std::string date_only(const Json& utc) {
	return written_time(utc, date_part);
}

std::string clock(const Json& utc) {
	return written_time(utc, [](const js::LocalTime& at) { return two_digits(at.hour) + ":" + two_digits(at.minute); });
}

std::string input_time(const Json& utc) {
	const std::optional<js::LocalTime> at = local_time_of(utc.as_string());
	if (!at) return "";
	std::array<char, 48> text{};
	std::snprintf(text.data(), text.size(), "%04d-%02d-%02dT%02d:%02d", at->year, at->month, at->day, at->hour, at->minute);
	return text.data();
}

std::string date_time_of(double epoch_ms) {
	if (!(std::abs(epoch_ms) <= kMaxTimeMs)) return std::string(kNothing);
	return date_time_part(js::local_time(static_cast<std::int64_t>(epoch_ms)));
}

std::string calendar_day(std::string_view date) {
	const std::optional<std::chrono::sys_days> day = parse_day(date);
	if (!day) return std::string(date);
	const std::chrono::year_month_day parts{ *day };
	const js::LocalTime at{ .year = static_cast<int>(parts.year()), .month = static_cast<int>(static_cast<unsigned>(parts.month())), .day = static_cast<int>(static_cast<unsigned>(parts.day())) };
	return date_part(at) + " (" + kWeekdays[std::chrono::weekday(*day).c_encoding()] + ")";
}

std::string today() {
	return js::local_date(portus::now_ms());
}

std::string shifted_day(std::string_view date, int days) {
	const std::optional<std::chrono::sys_days> day = parse_day(date);
	if (!day) return js::local_date_shifted(portus::now_ms(), days);
	const std::chrono::year_month_day moved{ *day + std::chrono::days(days) };
	std::array<char, 48> text{};
	std::snprintf(text.data(), text.size(), "%04d-%02u-%02u", static_cast<int>(moved.year()), static_cast<unsigned>(moved.month()), static_cast<unsigned>(moved.day()));
	return text.data();
}

std::string minutes(double value) {
	constexpr double kPerHour = 60;
	const double whole = std::isfinite(value) ? std::round(value) : 0;
	if (whole < kPerHour) return fixed(whole, 0) + "分";
	const double rest = std::fmod(whole, kPerHour);
	return fixed(std::floor(whole / kPerHour), 0) + "時間" + (rest > 0 ? fixed(rest, 0) + "分" : "");
}

std::string elapsed(double ms) {
	constexpr double kSecondsPerMinute = 60;
	const double seconds = std::round(ms / 100) / 10;
	if (!std::isfinite(seconds)) return std::string(kNothing);
	if (seconds < kSecondsPerMinute) return fixed(seconds, 1) + "s";
	const double whole_minutes = std::floor(seconds / kSecondsPerMinute);
	return fixed(whole_minutes, 0) + "m " + fixed(std::round(seconds - whole_minutes * kSecondsPerMinute), 0) + "s";
}

std::string ago(const Json& time, std::int64_t now_ms) {
	const std::string& text = time.as_string();
	if (text.empty()) return std::string(kNothing);
	const std::optional<std::int64_t> at = text.contains('T') ? js::parse_date(text) : js::parse_utc(text);
	if (!at) return text;
	const std::int64_t passed = now_ms - *at;
	if (passed < 0) return date_time(time);
	if (passed < kMinuteMs) return "たった今";
	if (passed < kHourMs) return std::to_string(passed / kMinuteMs) + "分前";
	if (passed < kDayMs) return std::to_string(passed / kHourMs) + "時間前";
	if (passed < kMonthMs) return std::to_string(passed / kDayMs) + "日前";
	if (passed < kYearMs) return std::to_string(passed / kMonthMs) + "ヶ月前";
	return std::to_string(passed / kYearMs) + "年前";
}

}
