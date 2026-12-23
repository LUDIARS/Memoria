#include "js/local_time.hpp"

#include <cstdio>
#include <ctime>
#include <stdexcept>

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

std::string local_date(std::int64_t epoch_ms) {
	const LocalTime at = local_time(epoch_ms);
	char text[48];
	std::snprintf(text, sizeof text, "%04d-%02d-%02d", at.year, at.month, at.day);
	return text;
}

}
