// Domain: usage-trends
#include "trends/day_series.hpp"

#include <cmath>

#include "js/local_time.hpp"

namespace memoria::server::trends {

namespace {

constexpr double kDayMs = 86'400'000;

}

std::vector<int> day_offsets(double days, std::int64_t now_ms) {
	std::vector<int> offsets;
	const int today = js::local_time(now_ms).day;
	//setDate は小数を 0 の方へ切り捨てる
	for (double back = days - 1; back >= 0; back -= 1) offsets.push_back(static_cast<int>(std::trunc(today - back)) - today);
	return offsets;
}

std::vector<std::string> day_names(double days, std::int64_t now_ms) {
	std::vector<std::string> names;
	for (const int offset : day_offsets(days, now_ms)) names.push_back(js::local_date_shifted(now_ms, offset));
	return names;
}

std::string first_day(double days, std::int64_t now_ms) {
	return js::local_date(static_cast<std::int64_t>(std::trunc(static_cast<double>(now_ms) - (days - 1) * kDayMs)));
}

}
