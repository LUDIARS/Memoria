#include "diary/memo_line.hpp"

#include <string_view>

#include <portus/json.hpp>
#include <portus/text.hpp>

#include "js/local_time.hpp"

namespace memoria::server::diary {

namespace {

std::string two_digits(int number) {
	return (number < 10 ? "0" : "") + std::to_string(number);
}

//text.trimEnd()
std::string_view without_trailing_space(const std::string& text) {
	const std::string_view trimmed = portus::ecma_trim(text);
	return trimmed.empty() ? trimmed : std::string_view(text).substr(0, static_cast<std::size_t>(trimmed.data() - text.data()) + trimmed.size());
}

}

void append_memo_line(db::Database& db, const Entries& entries, const std::string& line, std::int64_t now_ms) {
	const js::LocalTime now = js::local_time(now_ms);
	EntryPatch patch;
	patch.date = js::local_date(now_ms);
	const portus::Json row = entries.find(db, patch.date);
	const std::string& written = row.at("notes").as_string();
	const std::string_view previous = without_trailing_space(written);
	patch.notes = std::string(previous) + (previous.empty() ? "" : "\n") + two_digits(now.hour) + ":" + two_digits(now.minute) + " " + line;
	patch.status = row.at("status").is_null() ? "pending" : row.at("status").as_string();
	entries.save(db, patch);
}

}
