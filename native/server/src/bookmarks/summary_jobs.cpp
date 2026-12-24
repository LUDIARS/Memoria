// Domain: memo-and-diary
#include "bookmarks/summary_jobs.hpp"

#include <stdexcept>
#include <vector>

#include "bookmarks/saver.hpp"
#include "bookmarks/summarize.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::bookmarks {

using portus::Json;

namespace {

constexpr std::size_t kMaxError = 500;

void make_summary(const SummaryDeps& deps, double id) {
	const Json bookmark = deps.database.with([&](db::Database& db) { return find(db, id); });
	if (bookmark.is_null()) throw std::runtime_error("bookmark not found");
	try {
		const std::string& file = bookmark.at("html_path").as_string();
		if (!deps.files.exists(file)) throw std::runtime_error("html file missing");
		std::optional<std::string> html = deps.files.read(file);
		if (!html) throw std::runtime_error("html file unreadable");
		const Summary summary = summarize(deps.llm, { bookmark.at("url").as_string(), bookmark.at("title").as_string(), std::move(*html) });
		deps.database.with([&](db::Database& db) { save_summary(db, id, summary); });
		if (deps.on_done) deps.on_done(bookmark.at("title").as_string());
	} catch (const std::exception& error) {
		deps.database.with([&](db::Database& db) { fail_summary(db, id, js::slice_units(error.what(), kMaxError)); });
		throw;
	}
}

}

void enqueue_summary(const SummaryDeps& deps, double id) {
	const Json bookmark = deps.database.with([&](db::Database& db) { return find(db, id); });
	deps.queue.enqueue(Json::object({
		{ "kind", "summary" }, { "bookmarkId", id },
		{ "title", bookmark.is_null() ? Json("id=" + js::to_string(Json(id))) : bookmark.at("title") },
		{ "url", bookmark.is_null() ? Json("") : bookmark.at("url") },
	}), [deps, id] { make_summary(deps, id); });
}

std::size_t enqueue_pending_summaries(const SummaryDeps& deps) {
	if (!is_summary_automatic(deps.database)) {
		deps.database.with(skip_pending_summaries);
		return 0;
	}
	const std::vector<double> ids = deps.database.with(list_pending);
	for (const double id : ids) enqueue_summary(deps, id);
	return ids.size();
}

}
