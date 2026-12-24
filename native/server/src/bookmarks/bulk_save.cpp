// Domain: memo-and-diary
#include "bookmarks/bulk_save.hpp"

#include <exception>
#include <string>

#include <portus/util.hpp>

#include "js/coerce.hpp"

namespace memoria::server::bookmarks {

using portus::Json;

namespace {

bool is_http_url(const Json& url) {
	return url.is_string() && (portus::starts_with(url.as_string(), "http://") || portus::starts_with(url.as_string(), "https://"));
}

//保存したものは「まだ保存していない履歴」から外す
void forget_visit(db::SharedDatabase& database, const std::string& url) {
	database.with([&](db::Database& db) { db.prepare("DELETE FROM page_visits WHERE url = ?").bind_all(url).run(); });
}

//履歴に残っている題名。無ければ空
std::string visited_title(db::SharedDatabase& database, const std::string& url) {
	return database.with([&](db::Database& db) {
		return db.prepare("SELECT title FROM page_visits WHERE url = ?").bind_all(url).first([](const auto& row) { return row.column_text(0); }).value_or("");
	});
}

Json duplicate_result(const std::string& url, std::int64_t id) {
	return Json::object({ { "url", url }, { "status", "duplicate" }, { "id", id } });
}

Json save_new(const BulkSaveDeps& deps, const std::string& url) {
	const std::string visited = visited_title(deps.database, url);
	const FetchedPage page = deps.fetch_page(url);
	const std::string title = !visited.empty() ? visited : !page.title.empty() ? page.title : url;
	const SavedPage saved = save_page(deps.database, deps.files, url, title, page.html);
	if (!saved.duplicate) summarize_if_automatic(deps.database, deps.summaries, saved.id);
	forget_visit(deps.database, url);
	return saved.duplicate ? duplicate_result(url, saved.id) : Json::object({ { "url", url }, { "status", "queued" }, { "id", saved.id } });
}

Json save_one(const BulkSaveDeps& deps, const Json& wanted) {
	if (!is_http_url(wanted)) return Json::object({ { "url", js::to_string(wanted) }, { "status", "skipped" }, { "error", "invalid url" } });
	const std::string& url = wanted.as_string();
	if (const auto existing = find_saved(deps.database, url)) {
		forget_visit(deps.database, url);
		return duplicate_result(url, *existing);
	}
	try {
		return save_new(deps, url);
	} catch (const std::exception& error) {
		return Json::object({ { "url", url }, { "status", "error" }, { "error", error.what() } });
	}
}

}

Json save_urls(const BulkSaveDeps& deps, const Json& urls) {
	Json results = Json::array();
	for (const Json& url : urls.items()) results.push_back(save_one(deps, url));
	return results;
}

}
