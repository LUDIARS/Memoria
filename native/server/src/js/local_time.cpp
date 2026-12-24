// Domain: native-foundation
#include "js/local_time.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <stdexcept>

#include <portus/text.hpp>

namespace memoria::server::js {

LocalTime local_time(std::int64_t epoch_ms) {
	//負の時刻も -∞ の方へ切り捨てる
	const std::int64_t seconds = epoch_ms >= 0 ? epoch_ms / 1000 : -((-epoch_ms + 999) / 1000);
	const auto time = static_cast<std::time_t>(seconds);
	std::tm parts{};
#ifdef _WIN32
	if (localtime_s(&parts, &time) != 0) throw std::out_of_range("time is out of range");
#else
	if (!localtime_r(&time, &parts)) throw std::out_of_range("time is out of range");
#endif
	return { parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min, parts.tm_sec, parts.tm_wday };
}

namespace {

std::string date_text(int year, int month, int day) {
	char text[48];
	std::snprintf(text, sizeof text, "%04d-%02d-%02d", year, month, day);
	return text;
}

}

std::string local_date(std::int64_t epoch_ms) {
	const LocalTime at = local_time(epoch_ms);
	return date_text(at.year, at.month, at.day);
}

std::string local_date_shifted(std::int64_t epoch_ms, int days) {
	const LocalTime at = local_time(epoch_ms);
	const std::chrono::year_month_day today{ std::chrono::year(at.year), std::chrono::month(static_cast<unsigned>(at.month)), std::chrono::day(static_cast<unsigned>(at.day)) };
	const std::chrono::year_month_day shifted{ std::chrono::sys_days(today) + std::chrono::days(days) };
	return date_text(static_cast<int>(shifted.year()), static_cast<int>(static_cast<unsigned>(shifted.month())), static_cast<int>(static_cast<unsigned>(shifted.day())));
}

std::int64_t shift_local_days(std::int64_t epoch_ms, int days) {
	constexpr std::int64_t kSecond = 1000;
	const LocalTime at = local_time(epoch_ms);
	std::tm wall{};
	wall.tm_year = at.year - 1900;
	wall.tm_mon = at.month - 1;
	wall.tm_mday = at.day + days;
	wall.tm_hour = at.hour;
	wall.tm_min = at.minute;
	wall.tm_sec = at.second;
	wall.tm_isdst = -1;		//ずらした先の日に夏時間かどうかは、OS に決めさせる
	const std::time_t shifted = std::mktime(&wall);
	if (shifted == static_cast<std::time_t>(-1)) throw std::out_of_range("time is out of range");
	return static_cast<std::int64_t>(shifted) * kSecond + ((epoch_ms % kSecond) + kSecond) % kSecond;
}

std::optional<std::int64_t> parse_utc(std::string_view text) {
	std::string iso(text);
	if (const std::size_t space = iso.find(' '); space != std::string::npos) iso[space] = 'T';
	//日付だけの形は Z を付けられないが、もともと UTC として読まれる
	if (iso.find('T') != std::string::npos) iso += 'Z';
	return portus::parse_iso8601_ms(iso);
}

}
