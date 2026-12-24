// Domain: word-clouds
#include "word_clouds/related_pages.hpp"

#include <cstddef>
#include <set>
#include <utility>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "word_clouds/store.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

namespace {

constexpr int kMaxMergeDepth = 2;		//まとめたものを、さらにまとめたものまで
constexpr int kMaxBookmarks = 16;
constexpr std::size_t kMaxMergedPages = 30;
constexpr std::size_t kSnippetUnits = 200;

Json page_of(const Json& url, const Json& title, const Json& snippet, const char* kind) {
	return Json::object({ { "url", url }, { "title", title }, { "snippet", js::slice_units(snippet.as_string(), kSnippetUnits) }, { "kind", kind } });
}

Json bookmark_page(const Json& bookmark) {
	return page_of(bookmark.at("url"), bookmark.at("title"), bookmark.at("summary"), "bookmark");
}

Json pages_at(db::Database& db, const SourceReader& sources, const Json& cloud, int depth);

Json merged_pages(db::Database& db, const SourceReader& sources, const Json& cloud, int depth) {
	Json pages = Json::array();
	std::set<std::string> seen;
	for (const Json& part : cloud.at("result").at("merged_from").items()) {
		const Json found = pages_at(db, sources, find(db, part.at("id").as_number()), depth + 1);
		for (const Json& page : found.items()) {
			if (pages.items().size() < kMaxMergedPages && seen.insert(page.at("url").as_string()).second) pages.push_back(page);
		}
	}
	return pages;
}

Json pages_at(db::Database& db, const SourceReader& sources, const Json& cloud, int depth) {
	Json pages = Json::array();
	if (cloud.is_null() || depth > kMaxMergeDepth) return pages;
	const std::string& origin = cloud.at("origin").as_string();
	if (origin == "dig" && js::truthy(cloud.at("origin_dig_id"))) {
		const Json session = sources.dig_session(db, cloud.at("origin_dig_id").as_number());
		for (const Json& source : session.at("result").at("sources").items()) {
			const std::string& url = source.at("url").as_string();
			const std::string& title = source.at("title").as_string();
			pages.push_back(page_of(url, title.empty() ? url : title, source.at("snippet"), "dig-source"));
		}
	} else if (origin == "bookmark" && js::truthy(cloud.at("origin_bookmark_id"))) {
		const Json bookmark = sources.bookmark(db, cloud.at("origin_bookmark_id").as_number());
		if (!bookmark.is_null()) pages.push_back(bookmark_page(bookmark));
	} else if (origin == "bookmarks") {
		const Json bookmarks = sources.bookmarks(db, std::nullopt, kMaxBookmarks);
		for (const Json& bookmark : bookmarks.items()) pages.push_back(bookmark_page(bookmark));
	} else if (origin == "merged") {
		return merged_pages(db, sources, cloud, depth);
	}
	return pages;
}

}

Json related_pages(db::Database& db, const SourceReader& sources, const Json& cloud) {
	return pages_at(db, sources, cloud, 0);
}

}
