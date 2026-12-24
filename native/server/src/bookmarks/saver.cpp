// Domain: memo-and-diary
#include "bookmarks/saver.hpp"

#include "bookmarks/store.hpp"
#include "js/text.hpp"
#include "settings/privacy.hpp"

namespace memoria::server::bookmarks {

namespace {

constexpr std::size_t kMaxTitle = 500;

}

std::optional<std::int64_t> find_saved(db::SharedDatabase& database, const std::string& url) {
	return database.with([&](db::Database& db) { return find_by_url(db, url); });
}

SavedPage save_page(db::SharedDatabase& database, const HtmlFiles& files, const std::string& url, const std::string& title, const std::string& html) {
	const std::string file = files.save(html);
	try {
		const SavedPage saved = database.with([&](db::Database& db) -> SavedPage {
			//ファイルを書いている間に、同じ URL の要求が先に終わっているかもしれない
			if (const auto existing = find_by_url(db, url)) return { *existing, "", true };
			const std::string kept = js::slice_units(title, kMaxTitle);
			return { insert(db, { url, kept, file }), kept, false };
		});
		if (saved.duplicate) files.remove(file);
		return saved;
	} catch (...) {
		files.remove(file);
		throw;
	}
}

bool is_summary_automatic(db::SharedDatabase& database) {
	return database.with([](db::Database& db) { return settings::feature_enabled(settings::load(db), "bookmarks_auto_summarize"); });
}

bool summarize_if_automatic(db::SharedDatabase& database, const SummaryQueue& summaries, std::int64_t bookmark_id) {
	if (is_summary_automatic(database)) {
		summaries.enqueue(bookmark_id);
		return true;
	}
	database.with([&](db::Database& db) { skip_summary(db, static_cast<double>(bookmark_id)); });
	return false;
}

}
