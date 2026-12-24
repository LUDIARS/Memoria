// Domain: dev-throughput
#include "dev_throughput/jst_day.hpp"

#include "js/date_parse.hpp"

namespace memoria::server::dev_throughput {

namespace {

constexpr std::int64_t kHourMs = 60 * 60 * 1000;
constexpr std::int64_t kJstOffsetMs = 9 * kHourMs;
constexpr std::int64_t kDayMs = 24 * kHourMs;
constexpr std::size_t kDateSize = 10;

}

std::string jst_day_of(std::int64_t epoch_ms) {
	return js::iso_string(static_cast<double>(epoch_ms + kJstOffsetMs)).substr(0, kDateSize);
}

std::vector<std::string> recent_jst_days(std::int64_t now_ms, std::size_t count) {
	std::vector<std::string> days;
	for (std::size_t i = 0; i < count; ++i) days.push_back(jst_day_of(now_ms - static_cast<std::int64_t>(i) * kDayMs));
	return days;
}

std::string jst_day_range(const std::string& day) {
	return day + "T00:00:00+09:00.." + day + "T23:59:59+09:00";
}

}
