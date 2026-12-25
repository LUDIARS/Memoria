// Domain: feed-ingestion
#include "rss/feeds.hpp"

#include "db/json_row.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

constexpr std::size_t kMaxErrorUnits = 300;

Json text_or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

//題名などは、フィードに書かれていなければ前のものを残す
void mark_fetched(db::Database& db, double id, const char* status, const Json& error, const ParsedFeed& feed) {
	db::execute(db, R"sql(
		UPDATE rss_feeds
		SET last_fetched_at = datetime('now'),
		    last_status = ?,
		    last_error = ?,
		    title = COALESCE(?, title),
		    site_url = COALESCE(?, site_url),
		    description = COALESCE(?, description)
		WHERE id = ?)sql", { status, error, text_or_null(feed.title), text_or_null(feed.site_url), text_or_null(feed.description), id });
}

}

Json list_feeds(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT f.*,
		       (SELECT COUNT(*) FROM rss_articles a WHERE a.feed_id = f.id) AS article_count,
		       (SELECT COUNT(*) FROM rss_articles a WHERE a.feed_id = f.id AND a.read_at IS NULL) AS unread_count
		FROM rss_feeds f
		ORDER BY f.created_at DESC)sql");
}

Json find_feed(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM rss_feeds WHERE id = ?", { id });
}

bool is_registered(db::Database& db, const std::string& url) {
	return !db::select_one(db, "SELECT id FROM rss_feeds WHERE url = ?", { url }).is_null();
}

std::vector<double> enabled_feed_ids(db::Database& db, double limit) {
	std::vector<double> ids;
	const Json rows = db::select_all(db, "SELECT id FROM (SELECT id FROM rss_feeds WHERE enabled = 1 ORDER BY last_fetched_at, id LIMIT ?) ORDER BY id", { limit });
	for (const Json& row : rows.items()) ids.push_back(row.at("id").as_number());
	return ids;
}

std::optional<double> add_feed(db::Database& db, const NewFeed& feed) {
	if (is_registered(db, feed.url)) return std::nullopt;
	return static_cast<double>(db::execute(db, "INSERT INTO rss_feeds (url, kind, title, category) VALUES (?, ?, NULL, ?)",
		{ feed.url, feed.kind, text_or_null(feed.category) }).last_insert_rowid);
}

void update_feed(db::Database& db, double id, const FeedPatch& patch) {
	db::execute(db, "UPDATE rss_feeds SET enabled = COALESCE(?, enabled), category = COALESCE(?, category), title = COALESCE(?, title) WHERE id = ?",
		{ patch.enabled ? Json(*patch.enabled ? 1 : 0) : Json(), text_or_null(patch.category), text_or_null(patch.title), id });
}

bool remove_feed(db::Database& db, double id) {
	return db::execute(db, "DELETE FROM rss_feeds WHERE id = ?", { id }).changes > 0;
}

std::vector<double> save_fetched(db::Database& db, double id, const ParsedFeed& feed) {
	std::vector<double> added;
	{
		lapilli::sqlite::Transaction transaction(db);
		db::Statement known = db.prepare("SELECT id FROM rss_articles WHERE feed_id = ? AND guid = ?");
		db::Statement insert = db.prepare(R"sql(
			INSERT INTO rss_articles (feed_id, guid, url, title, summary, author, image_url, meta_json, published_at)
			VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?))sql");
		for (const FeedArticle& article : feed.articles) {
			known.bind_all(id, article.guid);
			const bool is_known = known.step();
			known.reset();
			if (is_known) continue;
			const std::optional<std::string> meta = article.meta.is_null() ? std::nullopt : std::optional(article.meta.dump());
			added.push_back(static_cast<double>(insert.bind_all(id, article.guid, article.url, article.title, article.summary, article.author, article.image_url,
				meta, article.published_at).run().last_insert_rowid));
		}
		transaction.commit();
	}
	mark_fetched(db, id, "ok", Json(), feed);
	return added;
}

void save_failure(db::Database& db, double id, const std::string& error) {
	mark_fetched(db, id, "error", slice_units(error, kMaxErrorUnits), {});
}

}
