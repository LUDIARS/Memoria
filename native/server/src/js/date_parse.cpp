#include "js/date_parse.hpp"

#include <chrono>
#include <cmath>
#include <ctime>
#include <stdexcept>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/local_time.hpp"

namespace memoria::server::js {

namespace {

constexpr double kMaxDateMs = 8.64e15;

std::optional<std::int64_t> wall_to_utc_by_mktime(std::int64_t wall_ms) {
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
	parts.tm_wday = -1;		//読めたときだけ曜日が入る (戻り値の -1 は 1969-12-31T23:59:59Z でもある)
	std::int64_t utc_ms = static_cast<std::int64_t>(std::mktime(&parts)) * 1000;
	if (parts.tm_wday == -1) return std::nullopt;

	//夏時間の終わりに 2 度ある時刻は、JavaScript と同じく先のほう (まだ夏時間) にする
	constexpr std::int64_t kHourMs = 3'600'000;
	if (parts.tm_isdst == 0 && local_time(utc_ms - kHourMs).hour == parts.tm_hour) utc_ms -= kHourMs;
	return utc_ms + time.subseconds().count();
}

}

std::optional<std::int64_t> local_wall_to_utc(std::int64_t wall_ms) {
	if (const auto utc = wall_to_utc_by_mktime(wall_ms)) return utc;
	//Windows の mktime は 1970 年より前を読まない。暦は 400 年で一巡するので、その先の同じ日の時差を使う
	constexpr std::int64_t kCalendarCycleMs = 146'097LL * 86'400'000;
	const auto later = wall_to_utc_by_mktime(wall_ms + kCalendarCycleMs);
	return later ? std::optional(*later - kCalendarCycleMs) : std::nullopt;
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
