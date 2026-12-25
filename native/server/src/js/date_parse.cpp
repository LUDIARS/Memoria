// Domain: native-foundation
#include "js/date_parse.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <ctime>
#include <stdexcept>

#include <portus/util.hpp>

#include "js/date_tokens.hpp"
#include "js/local_time.hpp"

namespace memoria::server::js {

namespace {

using Kind = DateToken::Kind;

constexpr double kMaxDateMs = 8.64e15;
constexpr std::int64_t kMsPerDay = 86'400'000;
//暦は、この年数ごとに曜日まで同じ並びを繰り返す
constexpr int kCycleYears = 400;
constexpr int kCycleDays = 146'097;
constexpr std::int64_t kCycleMs = kCycleDays * kMsPerDay;
constexpr int kMaxYears = 300'000;		//これより遠い年は Date に収まらない
constexpr int kMaxOffsetHours = 596'523;		//秒にして 32 ビットに収まるまで

bool is_between(int value, int low, int high) {
	return value >= low && value <= high;
}

std::optional<std::int64_t> wall_to_utc_by_mktime(std::int64_t wall_ms) {
	using namespace std::chrono;
	//std::chrono や C の時刻で扱えないほど遠い年は、同じ時間帯の決まりが当てはまる近い年に直して読む
	constexpr std::int64_t kFarMs = 10 * kCycleMs;
	if (const std::int64_t sign = wall_ms < 0 ? -1 : 1; wall_ms * sign > kFarMs) {
		const std::int64_t shift = (wall_ms / kCycleMs - sign) * kCycleMs;
		const std::optional<std::int64_t> near = local_wall_to_utc(wall_ms - shift);
		return near ? std::optional(*near + shift) : std::nullopt;
	}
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

//順に埋めていく数の並び
template <std::size_t N>
struct Slots {
	std::array<int, N> values{};
	std::size_t used = 0;

	bool add(int value) {
		if (used == N) return false;
		values[used++] = value;
		return true;
	}
	void fill(int value) {
		while (add(value)) {}
	}
};

struct DayParts : Slots<3> {
	std::optional<int> named_month;
	bool is_iso = false;

	//1970-01-01 からの日数
	[[nodiscard]] std::optional<std::int64_t> days() {
		if (used == 0) return std::nullopt;
		fill(1);
		const auto [first, second, third] = values;
		int year = 0;
		int month = 0;
		int day = 0;
		if (named_month) {
			month = *named_month;
			const bool starts_with_day = is_between(first, 1, 31);
			day = starts_with_day ? first : second;
			year = starts_with_day ? second : first;
		} else if (is_iso || !is_between(first, 1, 31)) {
			year = first;
			month = second;
			day = third;
		} else {
			month = first;
			day = second;
			year = third;
		}
		if (!is_iso && is_between(year, 0, 49)) year += 2000;
		else if (!is_iso && is_between(year, 50, 99)) year += 1900;
		if (!is_between(year, -kMaxYears, kMaxYears) || !is_between(month, 1, 12) || !is_between(day, 1, 31)) return std::nullopt;
		//31 日の無い月の 31 日は、翌月へ繰り越す
		return days_before(year, month) + day - 1;
	}

private:
	static std::int64_t days_before(int year, int month) {
		//std::chrono が扱える年に直して数える
		const int cycles = (year - 2000) / kCycleYears - ((year - 2000) % kCycleYears < 0 ? 1 : 0);
		using namespace std::chrono;
		const sys_days first = std::chrono::year(year - cycles * kCycleYears) / std::chrono::month(static_cast<unsigned>(month)) / std::chrono::day(1);
		return first.time_since_epoch().count() + static_cast<std::int64_t>(cycles) * kCycleDays;
	}
};

struct TimeParts : Slots<4> {
	std::optional<int> half_day;		//午前なら 0、午後なら 12

	//n は、いま埋めている所 (分・秒・ミリ秒) に入る数か
	[[nodiscard]] bool expects(int n) const {
		return ((used == 1 || used == 2) && is_between(n, 0, 59)) || (used == 3 && is_between(n, 0, 999));
	}
	void add_last(int n) {
		add(n);
		fill(0);
	}
	[[nodiscard]] std::optional<std::int64_t> milliseconds() {
		fill(0);
		auto [hour, minute, second, ms] = values;
		if (half_day) {
			if (!is_between(hour, 0, 12)) return std::nullopt;
			hour = hour % 12 + *half_day;
		}
		const bool is_midnight_24 = hour == 24 && minute <= 0 && second <= 0 && ms <= 0;
		if (!is_midnight_24 && !(is_between(hour, 0, 23) && is_between(minute, 0, 59) && is_between(second, 0, 59) && is_between(ms, 0, 999))) return std::nullopt;
		return ((hour * 60LL + minute) * 60 + second) * 1000 + ms;
	}
};

struct ZoneParts {
	std::optional<int> sign;
	std::optional<int> hour;
	std::optional<int> minute;

	void set(int hours) {
		sign = hours < 0 ? -1 : 1;
		hour = hours * *sign;
		minute = 0;
	}
	[[nodiscard]] bool is_utc() const { return hour == 0 && minute == 0; }
	[[nodiscard]] bool expects_minute(int n) const { return hour && !minute && is_between(n, 0, 59); }
	//時差のミリ秒
	[[nodiscard]] std::int64_t milliseconds() const { return static_cast<std::int64_t>(*sign) * (hour.value_or(0) * 60LL + minute.value_or(0)) * 60'000; }
};

//ISO の形を読めるところまで読み、残りを昔ながらの緩い形として読む
class DateReader {
public:
	explicit DateReader(std::string_view text) : tokens_(text) {}

	[[nodiscard]] std::optional<std::int64_t> read() {
		const DateToken rest = read_iso();
		if (rest.kind == Kind::invalid || !read_loose(rest)) return std::nullopt;
		const std::optional<std::int64_t> days = day_.days();
		const std::optional<std::int64_t> time = time_.milliseconds();
		if (!days || !time) return std::nullopt;
		const std::int64_t wall = *days * kMsPerDay + *time;
		const std::optional<std::int64_t> at = zone_.sign ? std::optional(wall - zone_.milliseconds()) : local_wall_to_utc(wall);
		return at && std::fabs(static_cast<double>(*at)) <= kMaxDateMs ? at : std::nullopt;
	}

private:
	static DateToken invalid() { return { Kind::invalid, 0, 0 }; }

	//戻り値は、緩い形として読み続ける最初の単位。全部読めれば end、時刻の途中で形が崩れたら invalid
	DateToken read_iso() {
		if (tokens_.peek().is_sign()) {
			const DateToken sign = tokens_.take();
			if (!tokens_.peek().is_number_of(6)) return sign;
			const int year = tokens_.take().value;
			if (sign.sign() < 0 && year == 0) return sign;
			day_.add(sign.sign() * year);
		} else if (tokens_.peek().is_number_of(4)) {
			day_.add(tokens_.take().value);
		} else {
			return tokens_.take();
		}
		for (const int last : { 12, 31 }) {
			if (!tokens_.skip('-')) break;
			if (!tokens_.peek().is_number_of(2) || !is_between(tokens_.peek().value, 1, last)) return tokens_.take();
			day_.add(tokens_.take().value);
		}
		if (tokens_.peek().kind == Kind::time_mark) {
			tokens_.take();
			if (!read_iso_time() || !read_iso_zone() || !tokens_.peek().is_end()) return invalid();
		} else if (!tokens_.peek().is_end()) {
			return tokens_.take();
		}
		if (!zone_.hour && time_.used == 0) zone_.set(0);		//日付だけなら UTC
		day_.is_iso = true;
		return {};
	}

	bool read_two_digits(int last, Slots<4>& out) {
		if (!tokens_.peek().is_number_of(2) || !is_between(tokens_.peek().value, 0, last)) return false;
		return out.add(tokens_.take().value);
	}

	bool read_iso_time() {
		if (!read_two_digits(24, time_) || !tokens_.skip(':')) return false;
		const bool is_24 = time_.values[0] == 24;		//24:00 だけは翌日の 0 時として読む
		if (!read_two_digits(is_24 ? 0 : 59, time_)) return false;
		if (!tokens_.skip(':')) return true;
		if (!read_two_digits(is_24 ? 0 : 59, time_)) return false;
		if (!tokens_.skip('.')) return true;
		if (!tokens_.peek().is_number() || (is_24 && tokens_.peek().value > 0)) return false;
		return time_.add(tokens_.take().as_milliseconds());
	}

	bool read_iso_zone() {
		if (tokens_.peek().is_z()) {
			tokens_.take();
			zone_.set(0);
			return true;
		}
		if (!tokens_.peek().is_sign()) return true;
		zone_.sign = tokens_.take().sign();
		if (tokens_.peek().is_number_of(4)) {
			const int hhmm = tokens_.take().value;
			zone_.hour = hhmm / 100;
			zone_.minute = hhmm % 100;
			return *zone_.hour <= 23 && *zone_.minute <= 59;
		}
		Slots<4> parts;
		if (!read_two_digits(23, parts) || !tokens_.skip(':') || !read_two_digits(59, parts)) return false;
		zone_.hour = parts.values[0];
		zone_.minute = parts.values[1];
		return true;
	}

	bool read_loose(DateToken token) {
		bool has_read_number = day_.used > 0;
		for (; !token.is_end(); token = tokens_.take()) {
			if (token.is_number()) {
				has_read_number = true;
				if (!read_loose_number(token.value)) return false;
			} else if (token.kind == Kind::half_day && time_.used > 0) {
				time_.half_day = token.value;
			} else if (token.kind == Kind::month) {
				day_.named_month = token.value;
				tokens_.skip('-');
			} else if (token.kind == Kind::zone && has_read_number) {
				zone_.set(token.value);
			} else if (is_word(token)) {
				//曜日のような知らない語は、最初の数の前だけにあってよい
				if (has_read_number || tokens_.peek().is_number()) return false;
			} else if (token.is_sign() && (zone_.is_utc() || time_.used > 0)) {
				has_read_number = true;
				if (!read_loose_offset(token.sign())) return false;
			} else if ((token.is_sign() || token.is_symbol(')')) && has_read_number) {
				return false;
			}
		}
		return true;
	}

	static bool is_word(const DateToken& token) {
		return token.kind == Kind::word || token.kind == Kind::half_day || token.kind == Kind::zone || token.kind == Kind::time_mark;
	}

	bool read_loose_number(int n) {
		if (tokens_.skip(':')) {
			if (tokens_.skip(':')) {		//"3::5" は 3 時 0 分 5 秒
				if (time_.used > 0) return false;
				time_.add(n);
				return time_.add(0);
			}
			if (!time_.add(n)) return false;
			tokens_.skip('.');
			return true;
		}
		if (tokens_.peek().is_symbol('.') && time_.expects(n)) {
			tokens_.take();
			time_.add(n);
			if (!tokens_.peek().is_number()) return false;
			time_.add_last(tokens_.take().as_milliseconds());
			return true;
		}
		if (zone_.expects_minute(n)) {
			zone_.minute = n;
			return true;
		}
		if (time_.expects(n)) {
			time_.add_last(n);
			const DateToken& next = tokens_.peek();
			return next.is_end() || next.kind == Kind::space || next.is_z() || next.is_sign();
		}
		if (!day_.add(n)) return false;
		tokens_.skip('.');
		tokens_.skip('-');
		return true;
	}

	//"+0900" "+9" "+09:" "-8" など
	bool read_loose_offset(int sign) {
		zone_.sign = sign;
		const DateToken number = tokens_.peek().is_number() ? tokens_.take() : DateToken{};
		if (tokens_.peek().is_symbol(':')) {
			if (number.value > kMaxOffsetHours) return false;
			zone_.hour = number.value;
			zone_.minute.reset();
			return true;
		}
		if (number.length < 1 || number.length > 4) return false;
		const bool has_minutes = number.length > 2;
		zone_.hour = has_minutes ? number.value / 100 : number.value;
		zone_.minute = has_minutes ? number.value % 100 : 0;
		return true;
	}

	DateTokens tokens_;
	DayParts day_;
	TimeParts time_;
	ZoneParts zone_;
};

}

std::optional<std::int64_t> local_wall_to_utc(std::int64_t wall_ms) {
	if (const auto utc = wall_to_utc_by_mktime(wall_ms)) return utc;
	//Windows の mktime は 1970 年より前を読まない。暦は 400 年で一巡するので、その先の同じ日の時差を使う
	constexpr std::int64_t kCalendarCycleMs = 146'097LL * 86'400'000;
	const auto later = wall_to_utc_by_mktime(wall_ms + kCalendarCycleMs);
	return later ? std::optional(*later - kCalendarCycleMs) : std::nullopt;
}

std::optional<std::int64_t> parse_date(std::string_view text) {
	return DateReader(text).read();
}

std::string iso_string(double epoch_ms) {
	if (!(std::fabs(epoch_ms) <= kMaxDateMs)) throw std::out_of_range("Invalid time value");
	return portus::iso_time(static_cast<std::int64_t>(epoch_ms));
}

std::optional<std::string> as_iso_time(std::string_view text) {
	const std::optional<std::int64_t> epoch_ms = parse_date(text);
	if (!epoch_ms) return std::nullopt;
	return iso_string(static_cast<double>(*epoch_ms));
}

}
