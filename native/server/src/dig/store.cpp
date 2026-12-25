// Domain: feed-ingestion
#include "dig/store.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "js/coerce.hpp"
#include "js/lower_case.hpp"
#include "js/text.hpp"

namespace memoria::server::dig {

using portus::Json;

namespace {

constexpr int kListLimit = 30;
constexpr int kThemeLimit = 60;
constexpr int kContextSessions = 8;
constexpr std::size_t kContextTopics = 30;
constexpr std::size_t kContextSources = 30;
constexpr std::size_t kMaxErrorUnits = 500;

Json text_or_null(const std::string& text) {
	return text.empty() ? Json() : Json(text);
}

using TopicCount = std::pair<std::string, int>;

//多い順。同じ数なら、先に出てきたほうが先
std::vector<std::string> most_common(std::vector<TopicCount> topics) {
	std::ranges::stable_sort(topics, std::greater<>(), &TopicCount::second);
	std::vector<std::string> names;
	for (std::size_t i = 0; i < std::min(topics.size(), kContextTopics); ++i) names.push_back(std::move(topics[i].first));
	return names;
}

}

std::int64_t insert(db::Database& db, const std::string& query, const std::optional<std::string>& theme, const std::optional<ReviewOrigin>& origin) {
	const auto column = [&](std::string ReviewOrigin::*member) { return origin ? Json((*origin).*member) : Json(); };
	return db::execute(db, "INSERT INTO dig_sessions (query, theme, origin_kind, origin_repo, origin_date, origin_file) VALUES (?, ?, ?, ?, ?, ?)", {
		query, text_or_null(theme.value_or("")), origin ? Json("review") : Json(), column(&ReviewOrigin::repo), column(&ReviewOrigin::date), column(&ReviewOrigin::file),
	}).last_insert_rowid;
}

Json find(db::Database& db, double id) {
	Json row = db::select_one(db, "SELECT * FROM dig_sessions WHERE id = ?", { id });
	if (row.is_null()) return row;
	row.set("result", db::parsed_or_null(row.at("result_json")));
	row.set("preview", db::parsed_or_null(row.at("preview_json")));
	row.set("raw_results", db::parsed_or_null(row.at("raw_results_json")));
	return row;
}

Json list(db::Database& db, const std::optional<std::string>& theme) {
	const std::string where = theme ? " WHERE theme = ?" : "";
	std::vector<Json> values;
	if (theme) values.emplace_back(*theme);
	values.emplace_back(kListLimit);
	return db::select_all(db, ("SELECT id, query, theme, status, created_at FROM dig_sessions" + where + " ORDER BY id DESC LIMIT ?").c_str(), values);
}

Json list_themes(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT theme AS theme, COUNT(*) AS session_count, MAX(created_at) AS last_at,
		       (SELECT query FROM dig_sessions s2 WHERE s2.theme = s.theme ORDER BY s2.created_at DESC LIMIT 1) AS last_query
		FROM dig_sessions s
		WHERE theme IS NOT NULL AND theme <> ''
		GROUP BY theme
		ORDER BY last_at DESC
		LIMIT ?)sql", { kThemeLimit });
}

Json list_for_review(db::Database& db, const ReviewOrigin& origin) {
	return db::select_all(db, R"sql(
		SELECT id, query, theme, status, error, result_json, preview_json, raw_results_json,
		       created_at, origin_kind, origin_repo, origin_date, origin_file
		FROM dig_sessions
		WHERE origin_kind = 'review' AND origin_repo = ? AND origin_date = ? AND origin_file = ?
		ORDER BY created_at DESC)sql", { origin.repo, origin.date, origin.file });
}

ThemeContext theme_context(db::Database& db, const std::string& theme) {
	const Json sessions = db::select_all(db, R"sql(
		SELECT id, query, result_json FROM dig_sessions
		WHERE theme = ? AND status = 'done' AND result_json IS NOT NULL
		ORDER BY id DESC LIMIT ?)sql", { theme, kContextSessions });
	ThemeContext context;
	std::vector<TopicCount> topics;
	std::unordered_map<std::string, std::size_t> positions;
	for (const Json& session : sessions.items()) {
		context.queries.push_back(session.at("query").as_string());
		const Json result = db::parsed_or_null(session.at("result_json"));
		for (const Json& source : result.at("sources").items()) {
			const std::string& url = source.at("url").as_string();
			if (!url.empty() && context.source_urls.size() < kContextSources) context.source_urls.push_back(url);
			for (const Json& topic : source.at("topics").items()) {
				const std::string name = js::to_lower_case(portus::ecma_trim(js::to_string(topic)));
				if (name.empty()) continue;
				const auto [found, added] = positions.try_emplace(name, topics.size());
				if (added) topics.emplace_back(name, 0);
				topics[found->second].second += 1;
			}
		}
	}
	context.topics = most_common(std::move(topics));
	return context;
}

void save_search(db::Database& db, double id, const Json& results) {
	db::execute(db, "UPDATE dig_sessions SET raw_results_json = ? WHERE id = ?", { results.dump(), id });
}

void save_preview(db::Database& db, double id, const Json& preview) {
	db::execute(db, "UPDATE dig_sessions SET preview_json = ? WHERE id = ?", { preview.dump(), id });
}

void save_research(db::Database& db, double id, const Json& result) {
	db::execute(db, "UPDATE dig_sessions SET status = 'done', result_json = ?, error = NULL WHERE id = ?", { result.dump(), id });
}

void fail(db::Database& db, double id, std::string_view error) {
	db::execute(db, "UPDATE dig_sessions SET status = 'error', result_json = NULL, error = ? WHERE id = ?", { js::slice_units(error, kMaxErrorUnits), id });
}

std::size_t fail_interrupted(db::Database& db) {
	return static_cast<std::size_t>(db::execute(db, "UPDATE dig_sessions SET status = 'error', error = ? WHERE status = 'pending'", { "Memoria の再起動で、途中で止まりました。もう一度始めてください" }).changes);
}

bool remove(db::Database& db, double id) {
	return db::execute(db, "DELETE FROM dig_sessions WHERE id = ?", { id }).changes > 0;
}

}
