// Domain: memo-and-diary
#include "diary/saved_things.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "diary/values.hpp"
#include "js/text.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kSummaryUnits = 600;
constexpr std::size_t kSnippetUnits = 200;
constexpr std::size_t kMaxSources = 8;

Json count_on(db::Database& db, const char* sql, const std::string& date) {
	return db::select_one(db, sql, { date }).at("n");
}

Json page_of(db::Database& db, std::string sql, const std::string& date, const std::optional<ListPage>& page) {
	std::vector<Json> values = { date };
	if (page) {
		sql += " LIMIT ? OFFSET ?";
		values.insert(values.end(), { page->limit, page->offset });
	}
	return db::select_all(db, sql.c_str(), values);
}

//(value || '').slice(0, units)
std::string short_text(const Json& value, std::size_t units) {
	if (!js::truthy(value)) return "";
	if (!value.is_string()) throw std::invalid_argument("dig: slice is not a function");
	return js::slice_units(value.as_string(), units);
}

Json text_or_empty(const Json& value) {
	return js::truthy(value) ? value : Json("");
}

Json with_sources(const Json& dig, const Json& summary, std::size_t source_count, Json sources) {
	return Json::object({
		{ "id", dig.at("id") }, { "query", dig.at("query") }, { "status", dig.at("status") }, { "created_at", dig.at("created_at") },
		{ "summary", short_text(summary, kSummaryUnits) }, { "source_count", source_count }, { "sources", std::move(sources) },
	});
}

}

Json bookmarks_on(db::Database& db, const std::string& date, const std::optional<ListPage>& page) {
	Json created = page_of(db, R"sql(
		SELECT id, url, title, summary, created_at
		FROM bookmarks
		WHERE date(created_at, 'localtime') = ?
		ORDER BY created_at ASC)sql", date, page);
	Json accessed = page_of(db, R"sql(
		SELECT b.id, b.url, b.title,
		       MIN(a.accessed_at) AS first_accessed_at,
		       MAX(a.accessed_at) AS last_accessed_at,
		       COUNT(*) AS access_count
		FROM accesses a
		JOIN bookmarks b ON b.id = a.bookmark_id
		WHERE date(a.accessed_at, 'localtime') = ?
		GROUP BY b.id
		ORDER BY access_count DESC, last_accessed_at DESC)sql", date, page);
	return Json::object({
		{ "created", std::move(created) }, { "accessed", std::move(accessed) },
		{ "created_total", count_on(db, "SELECT COUNT(*) AS n FROM bookmarks WHERE date(created_at, 'localtime') = ?", date) },
		{ "accessed_total", count_on(db, R"sql(
			SELECT COUNT(DISTINCT b.id) AS n
			FROM accesses a
			JOIN bookmarks b ON b.id = a.bookmark_id
			WHERE date(a.accessed_at, 'localtime') = ?)sql", date) },
	});
}

Json digs_on(db::Database& db, const std::string& date) {
	Json out = Json::array();
	const Json rows = db::select_all(db, R"sql(
		SELECT id, query, status, created_at, result_json FROM dig_sessions
		WHERE date(created_at, 'localtime') = ?
		ORDER BY created_at ASC)sql", { date });
	for (Json row : rows.items()) {
		row.set("result", db::parsed_or_null(row.at("result_json")));
		out.push_back(std::move(row));
	}
	return out;
}

Json dig_material(const Json& dig) {
	const Json& result = dig.at("result");
	const Json::Array& sources = result.at("sources").items();
	Json shown = Json::array();
	for (std::size_t at = 0; at < std::min(sources.size(), kMaxSources); ++at) {
		const Json& source = sources[at];
		shown.push_back(Json::object({
			{ "url", text_or_empty(js::property(source, "url")) }, { "title", text_or_empty(js::property(source, "title")) },
			{ "snippet", short_text(js::property(source, "snippet"), kSnippetUnits) },
		}));
	}
	return with_sources(dig, result.at("summary"), sources.size(), std::move(shown));
}

Json dig_list_item(const Json& dig) {
	const Json& result = dig.at("result");
	const Json& sources = result.at("sources");
	if (!sources.is_null() && !sources.is_array()) throw std::invalid_argument("dig: sources is not an array");
	Json shown = Json::array();
	for (std::size_t at = 0; at < std::min(sources.items().size(), kMaxSources); ++at) {
		const Json& source = sources.items()[at];
		const Json snippet = short_text(js::property(source, "snippet"), kSnippetUnits);
		Json view = Json::object();
		for (const char* key : { "url", "title" }) {
			if (const Json* value = source.find(key)) view.set(key, *value);
		}
		view.set("snippet", snippet);
		shown.push_back(std::move(view));
	}
	return with_sources(dig, result.at("summary"), sources.items().size(), std::move(shown));
}

}
