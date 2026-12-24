// Domain: memo-and-diary
#include "diary/quick_note.hpp"

#include <portus/text.hpp>

#include "js/local_time.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

std::string two_digits(int value) {
	return (value < 10 ? "0" : "") + std::to_string(value);
}

//text.trimEnd()
std::string without_trailing_space(const std::string& text) {
	//頭に印を置けば、前の空白は残る
	const std::string marked = "x" + text;
	return std::string(portus::ecma_trim(marked).substr(1));
}

}

void append_note(db::Database& db, const Entries& entries, const std::string& line, std::int64_t now_ms) {
	const std::string date = js::local_date(now_ms);
	const Json row = entries.find(db, date);
	const std::string previous = without_trailing_space(row.at("notes").as_string());
	const js::LocalTime now = js::local_time(now_ms);
	const std::string added = two_digits(now.hour) + ":" + two_digits(now.minute) + " " + line;
	EntryPatch patch;
	patch.date = date;
	patch.notes = previous.empty() ? added : previous + "\n" + added;
	patch.status = row.at("status").is_string() ? row.at("status").as_string() : "pending";
	entries.save(db, patch);
}

}
