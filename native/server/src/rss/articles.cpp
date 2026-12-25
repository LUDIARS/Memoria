// Domain: feed-ingestion
#include "rss/articles.hpp"

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

constexpr double kMaxListed = 200;
constexpr double kMsPerHour = 3'600'000;
constexpr const char* kSelect = R"sql(
	SELECT a.*, f.title AS feed_title, f.kind AS feed_kind, f.category AS feed_category
	FROM rss_articles a
	JOIN rss_feeds f ON f.id = a.feed_id )sql";

std::vector<double> ids_of(const Json& rows) {
	std::vector<double> ids;
	for (const Json& row : rows.items()) ids.push_back(row.at("id").as_number());
	return ids;
}

Json or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

}

Json list_articles(db::Database& db, const ArticleFilter& filter) {
	std::string where;
	std::vector<Json> values;
	const auto require = [&](const char* condition) { where += std::string(where.empty() ? "WHERE " : " AND ") + condition; };
	const auto require_value = [&](const char* condition, const auto& value) {
		if (!value) return;
		require(condition);
		values.emplace_back(*value);
	};
	require_value("a.feed_id = ?", filter.feed_id);
	require_value("f.category = ?", filter.category);
	require_value("f.kind = ?", filter.kind);
	require_value("a.ai_score >= ?", filter.min_score);
	if (filter.is_unread_only) require("a.read_at IS NULL");
	if (filter.is_starred_only) require("a.starred = 1");
	values.emplace_back(http::js_min(kMaxListed, http::js_max(1, filter.limit)));
	values.emplace_back(http::js_max(0, filter.offset));
	const char* order = filter.is_by_score ? " ORDER BY (a.ai_score IS NULL), a.ai_score DESC, a.published_at DESC" : " ORDER BY a.published_at DESC, a.id DESC";
	return db::select_all(db, (kSelect + where + order + " LIMIT ? OFFSET ?").c_str(), values);
}

Json list_recent_top(db::Database& db, double hours, double limit) {
	const std::string since = portus::iso_time(portus::now_ms() - static_cast<std::int64_t>(hours * kMsPerHour));
	return db::select_all(db, (std::string(kSelect) + R"sql(
		WHERE COALESCE(a.published_at, a.fetched_at) >= ?
		ORDER BY (a.ai_score IS NULL), a.ai_score DESC, a.published_at DESC
		LIMIT ?)sql").c_str(), { since, limit });
}

Json list_fetched_within(db::Database& db, double minutes, double limit) {
	return db::select_all(db, (std::string(kSelect) + R"sql(
		WHERE a.fetched_at >= datetime('now', ?)
		ORDER BY a.fetched_at DESC, a.id DESC
		LIMIT ?)sql").c_str(), { "-" + js::to_string(minutes) + " minutes", limit });
}

Json list_to_notify(db::Database& db, double min_score, double limit) {
	return db::select_all(db, (std::string(kSelect) + R"sql(
		WHERE a.ai_status = 'done' AND a.ai_score >= ? AND a.notified_at IS NULL AND a.read_at IS NULL
		ORDER BY a.ai_score DESC LIMIT ?)sql").c_str(), { min_score, limit });
}

Json find_article(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM rss_articles WHERE id = ?", { id });
}

std::vector<double> unscored_ids(db::Database& db, double limit) {
	return ids_of(db::select_all(db, "SELECT id FROM rss_articles WHERE ai_status = 'pending' ORDER BY published_at DESC, id DESC LIMIT ?", { limit }));
}

std::vector<double> unsummarized_ids(db::Database& db, double min_score, double limit) {
	return ids_of(db::select_all(db, R"sql(
		SELECT id FROM rss_articles
		WHERE ai_summary IS NULL AND ai_score >= ?
		ORDER BY ai_score DESC, published_at DESC LIMIT ?)sql", { min_score, limit }));
}

void save_score(db::Database& db, double id, const Score& score) {
	db::execute(db, "UPDATE rss_articles SET ai_score = ?, ai_reason = ?, ai_matched = ?, ai_status = ? WHERE id = ?",
		{ score.value ? Json(*score.value) : Json(), or_null(score.reason), or_null(score.matched), score.status, id });
}

void save_summary(db::Database& db, double id, const std::string& summary) {
	db::execute(db, "UPDATE rss_articles SET ai_summary = ? WHERE id = ?", { summary, id });
}

void mark_read(db::Database& db, double id, bool is_read) {
	db::execute(db, "UPDATE rss_articles SET read_at = ? WHERE id = ?", { is_read ? Json(portus::iso_time(portus::now_ms())) : Json(), id });
}

void mark_starred(db::Database& db, double id, bool is_starred) {
	db::execute(db, "UPDATE rss_articles SET starred = ? WHERE id = ?", { is_starred ? 1 : 0, id });
}

void mark_notified(db::Database& db, double id) {
	db::execute(db, "UPDATE rss_articles SET notified_at = datetime('now') WHERE id = ?", { id });
}

std::size_t reset_scores(db::Database& db) {
	return static_cast<std::size_t>(db::execute(db, "UPDATE rss_articles SET ai_status = 'pending' WHERE ai_status IN ('done', 'skip')").changes);
}

}
