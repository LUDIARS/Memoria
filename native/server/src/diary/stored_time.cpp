#include "diary/stored_time.hpp"

#include <cstddef>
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

}

std::optional<std::int64_t> parse_stored_time(std::string_view text) {
	if (text.empty()) return std::nullopt;
	if (text.find_first_of("zZ") == std::string_view::npos && !ends_with_offset(text)) return js::parse_utc(text);
	std::string iso(text);
	if (iso.back() == 'z') iso.back() = 'Z';
	return js::parse_date(iso);
}

std::optional<int> local_hour(std::string_view text) {
	const std::optional<std::int64_t> time = parse_stored_time(text);
	if (!time) return std::nullopt;
	return js::local_time(*time).hour;
}

}
