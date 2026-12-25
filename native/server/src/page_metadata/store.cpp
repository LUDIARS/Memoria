// Domain: feed-ingestion
#include "page_metadata/store.hpp"

namespace memoria::server::page_metadata {

bool insert_pending(db::Database& db, std::string_view url) {
	return db.prepare("INSERT OR IGNORE INTO page_metadata (url, status) VALUES (?, 'pending')").bind_all(url).run().changes > 0;
}

std::vector<std::string> list_pending(db::Database& db, int limit) {
	std::vector<std::string> urls;
	db.prepare("SELECT url FROM page_metadata WHERE status = 'pending' ORDER BY rowid DESC LIMIT ?").bind_all(limit).for_each([&](const auto& row) { urls.push_back(row.column_text(0)); });
	return urls;
}

void update(db::Database& db, std::string_view url, const Patch& patch) {
	db.prepare(R"sql(
		UPDATE page_metadata
		   SET title = COALESCE(?, title), meta_description = COALESCE(?, meta_description), og_title = COALESCE(?, og_title),
		       og_description = COALESCE(?, og_description), og_image = COALESCE(?, og_image), og_type = COALESCE(?, og_type),
		       content_type = COALESCE(?, content_type), http_status = COALESCE(?, http_status), summary = COALESCE(?, summary),
		       kind = COALESCE(?, kind), status = COALESCE(?, status), error = ?, fetched_at = datetime('now')
		 WHERE url = ?)sql")
		.bind_all(patch.title, patch.meta_description, patch.og_title, patch.og_description, patch.og_image, patch.og_type,
			patch.content_type, patch.http_status, patch.summary, patch.kind, patch.status, patch.error, url)
		.run();
}

void remove(db::Database& db, std::string_view url) {
	db.prepare("DELETE FROM page_metadata WHERE url = ?").bind_all(url).run();
}

}
