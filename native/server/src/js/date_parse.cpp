#include "js/date_parse.hpp"

#include <chrono>
#include <cmath>
#include <ctime>
#include <stdexcept>

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::js {

namespace {

constexpr double kMaxDateMs = 8.64e15;

//時計の表示 (それを UTC とみなしたミリ秒) を、この PC の時間帯の時刻として読み直す
std::optional<std::int64_t> local_wall_to_utc(std::int64_t wall_ms) {
	using namespace std::chrono;
	const sys_time<milliseconds> wall{ milliseconds(wall_ms) };
	const auto midnight = floor<days>(wall);
	const year_month_day date{ midnight };
	const hh_mm_ss time{ wall - midnight };
	std::tm parts{};
	parts.tm_year = static_cast<int>(date.year()) - 1900;
	parts.tm_mon = static_cast<int>(static_cast<unsigned>(date.month())) - 1;
	parts.tm_mday = static_cast<int>(static_cast<unsigned>(date.day()));
	parts.tm_hour = static_cast<int>(time.hours().count());
	parts.tm_min = static_cast<int>(time.minutes().count());
	parts.tm_sec = static_cast<int>(time.seconds().count());
	parts.tm_isdst = -1;
	const std::time_t seconds = std::mktime(&parts);
	if (seconds == static_cast<std::time_t>(-1)) return std::nullopt;
	return static_cast<std::int64_t>(seconds) * 1000 + time.subseconds().count();
}

}

std::optional<std::int64_t> parse_date(std::string_view text) {
	std::string iso(text);
	if (const std::size_t space = iso.find(' '); space != std::string::npos) iso[space] = 'T';
	return portus::parse_iso8601_ms(iso, local_wall_to_utc);
}

std::string iso_string(double epoch_ms) {
	if (!(std::fabs(epoch_ms) <= kMaxDateMs)) throw std::out_of_range("Invalid time value");
	return portus::iso_time(static_cast<std::int64_t>(epoch_ms));
}

}
