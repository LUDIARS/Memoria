// Domain: memo-and-diary
#include "diary/stored_time.hpp"

#include <cstddef>
#include <cstdio>
#include <string>

#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::diary {

namespace {

//"+09:00" か "+0900" で終わるか
bool ends_with_offset(std::string_view text) {
	std::size_t at = text.size();
	const auto takes_digits = [&](int count) {
		for (; count > 0; --count) {
			if (at == 0 || text[at - 1] < '0' || text[at - 1] > '9') return false;
			--at;
		}
		return true;
	};
	if (!takes_digits(2)) return false;
	if (at > 0 && text[at - 1] == ':') --at;
	return takes_digits(2) && at > 0 && (text[at - 1] == '+' || text[at - 1] == '-');
}

//new Date(text)。V8 は小文字の z も読む
std::optional<std::int64_t> parse_as_js(std::string_view text) {
	std::string iso(text);
	if (iso.ends_with('z')) iso.back() = 'Z';
	return js::parse_date(iso);
}

std::string clock_text(std::int64_t time) {
	const js::LocalTime at = js::local_time(time);
	char text[32];
	std::snprintf(text, sizeof text, "%02d:%02d", at.hour, at.minute);
	return text;
}

}

std::optional<std::int64_t> parse_stored_time(std::string_view text) {
	if (text.empty()) return std::nullopt;
	if (text.find_first_of("zZ") == std::string_view::npos && !ends_with_offset(text)) return js::parse_utc(text);
	return parse_as_js(text);
}

std::optional<int> local_hour(std::string_view text) {
	const std::optional<std::int64_t> time = parse_stored_time(text);
	if (!time) return std::nullopt;
	return js::local_time(*time).hour;
}

std::optional<std::string> local_clock(std::string_view text) {
	const std::optional<std::int64_t> time = parse_stored_time(text);
	if (!time) return std::nullopt;
	return clock_text(*time);
}

std::string shown_clock(const std::string& text) {
	if (text.empty()) return "";
	const std::optional<std::int64_t> time = parse_as_js(text);
	return time ? clock_text(*time) : written_clock(text);
}

std::string written_clock(const std::string& text) {
	constexpr std::size_t kClockStart = 11;
	constexpr std::size_t kClockLength = 5;
	return text.size() > kClockStart ? text.substr(kClockStart, kClockLength) : "";
}

}
