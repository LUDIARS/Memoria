// Domain: clever-search
#include "clever_search/store.hpp"

#include <algorithm>
#include <stdexcept>
#include <vector>

#include "clever_search/query.hpp"
#include "db/json_row.hpp"

namespace memoria::server::clever_search {

using portus::Json;

namespace {

constexpr std::ptrdiff_t kIndexedCharacters = 3;		//全文検索の索引 (trigram) が使える長さ
constexpr double kReportVersion = 1;

std::ptrdiff_t characters_in(const std::string& text) {
	return std::ranges::count_if(text, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; });
}

std::string quoted_for_match(const std::string& term) {
	std::string out = "\"";
	for (const char c : term) out += c == '"' ? std::string("\"\"") : std::string(1, c);
	return out + "\"";
}

std::string pattern_for_like(const std::string& term) {
	std::string out = "%";
	for (const char c : term) {
		if (c == '%' || c == '_' || c == '\\') out += '\\';
		out += c;
	}
	return out + "%";
}

Json match_documents(db::Database& db, const std::vector<std::string>& terms) {
	std::string expression;
	for (const std::string& term : terms) expression += (expression.empty() ? "" : " AND ") + quoted_for_match(term);
	return db::select_all(db, R"sql(
		SELECT s.id, s.source_type, s.source_id, s.report_category,
		       s.title, s.content, s.occurred_at, s.source_subtype,
		       bm25(clever_search_fts, 6.0, 1.0) AS score
		FROM clever_search_fts
		JOIN clever_search_sources s ON s.id = clever_search_fts.rowid
		WHERE clever_search_fts MATCH ?
		ORDER BY score ASC, s.occurred_at DESC)sql", { expression });
}

Json scan_documents(db::Database& db, const std::vector<std::string>& terms) {
	std::string conditions;
	std::vector<Json> values;
	for (const std::string& term : terms) {
		conditions += std::string(conditions.empty() ? "" : " AND ") + "(title LIKE ? ESCAPE '\\' OR content LIKE ? ESCAPE '\\')";
		values.insert(values.end(), 2, pattern_for_like(term));
	}
	return db::select_all(db, (R"sql(
		SELECT id, source_type, source_id, report_category,
		       title, content, occurred_at, source_subtype, 0.0 AS score
		FROM clever_search_sources
		WHERE )sql" + conditions + " ORDER BY occurred_at DESC").c_str(), values);
}

constexpr const char* kReportColumns = "SELECT id, query, normalized_query, total_hits, report_json, search_elapsed_ms, created_at FROM clever_search_reports ";

}

Json search_documents(db::Database& db, const std::string& normalized_query) {
	const std::vector<std::string> terms = terms_of(normalized_query);
	if (terms.empty()) return Json::array();
	const bool can_match = std::ranges::all_of(terms, [](const std::string& term) { return characters_in(term) >= kIndexedCharacters; });
	return can_match ? match_documents(db, terms) : scan_documents(db, terms);
}

Json latest_report(db::Database& db, const std::string& normalized_query) {
	return db::select_one(db, (std::string(kReportColumns) + "WHERE normalized_query = ? ORDER BY created_at DESC, id DESC LIMIT 1").c_str(), { normalized_query });
}

Json find_report(db::Database& db, double id) {
	return db::select_one(db, (std::string(kReportColumns) + "WHERE id = ?").c_str(), { id });
}

Json list_reports(db::Database& db, double limit) {
	return db::select_all(db, R"sql(
		SELECT id, query, total_hits, search_elapsed_ms, created_at FROM clever_search_reports
		ORDER BY created_at DESC, id DESC LIMIT ?)sql", { limit });
}

std::int64_t save_report(db::Database& db, const Json& report) {
	return db::execute(db, R"sql(
		INSERT INTO clever_search_reports (query, normalized_query, total_hits, report_json, search_elapsed_ms, created_at)
		VALUES (?, ?, ?, ?, ?, ?))sql", {
		report.at("query"), report.at("normalizedQuery"), report.at("totalHits"), report.dump(), report.at("searchElapsedMs"), report.at("createdAt"),
	}).last_insert_rowid;
}

Json parse_report(const Json& row) {
	portus::JsonParseLimits limits;
	limits.lone_surrogates = portus::JsonLoneSurrogate::keep;		//抜き書きは、絵文字の途中で切れていることがある
	Json report = Json::parse(row.at("report_json").as_string(), limits);
	if (report.at("version").as_number() != kReportVersion || !report.at("categories").is_array()) {
		throw std::runtime_error("unsupported clever search report format for report " + row.at("id").dump());
	}
	return report;
}

}
