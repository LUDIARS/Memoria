// Domain: memo-and-diary
#include "diary/sections.hpp"

#include <algorithm>
#include <cstddef>

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "js/coerce.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kMaxSourceLength = 64;
constexpr std::size_t kMaxTitleUnits = 200;
constexpr std::size_t kMaxMarkdownBytes = 200 * 1024;

bool is_filled_text(const Json& value) {
	return value.is_string() && !js::trimmed(value).empty();
}

}

bool is_section_source(std::string_view source) {
	const auto is_allowed = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; };
	return !source.empty() && source.size() <= kMaxSourceLength && std::ranges::all_of(source, is_allowed);
}

std::variant<Section, std::string> read_section(const Json& body) {
	const Json& title = body.at("title");
	const Json& markdown = body.at("markdown");
	if (!is_filled_text(title)) return "title is required";
	if (portus::utf16_length(title.as_string()) > kMaxTitleUnits) return "title exceeds 200 chars";
	if (!is_filled_text(markdown)) return "markdown is required";
	if (markdown.as_string().size() > kMaxMarkdownBytes) return "markdown exceeds 200KB";
	return Section{ title.as_string(), markdown.as_string() };
}

Json list_sections(db::Database& db, const std::string& date) {
	return db::select_all(db, "SELECT date, source, title, markdown, created_at, updated_at FROM diary_sections WHERE date = ? ORDER BY created_at, source", { date });
}

Json find_section(db::Database& db, const std::string& date, const std::string& source) {
	return db::select_one(db, "SELECT date, source, title, markdown, created_at, updated_at FROM diary_sections WHERE date = ? AND source = ?", { date, source });
}

Json put_section(db::Database& db, const std::string& date, const std::string& source, const Section& section) {
	db::execute(db, R"sql(
		INSERT INTO diary_sections (date, source, title, markdown) VALUES (?, ?, ?, ?)
		ON CONFLICT(date, source) DO UPDATE SET
		  title = excluded.title, markdown = excluded.markdown, updated_at = datetime('now'))sql", { date, source, section.title, section.markdown });
	return find_section(db, date, source);
}

bool remove_section(db::Database& db, const std::string& date, const std::string& source) {
	return db::execute(db, "DELETE FROM diary_sections WHERE date = ? AND source = ?", { date, source }).changes > 0;
}

void remove_sections(db::Database& db, const std::string& date) {
	db::execute(db, "DELETE FROM diary_sections WHERE date = ?", { date });
}

}
