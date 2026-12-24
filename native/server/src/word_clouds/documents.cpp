// Domain: word-clouds
#include "word_clouds/documents.hpp"

#include <algorithm>
#include <cstddef>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

namespace {

constexpr std::size_t kMaxBookmarks = 80;
constexpr std::size_t kMaxSources = 30;
constexpr std::size_t kSummaryUnits = 800;
constexpr std::size_t kBodyUnits = 12'000;

std::string joined(const Json& names) {
	std::string out;
	for (const Json& name : names.items()) out += (out.empty() ? "" : ", ") + js::to_string(name);
	return out;
}

std::string separated(const std::string& documents, std::size_t index) {
	return documents + (index == 0 ? "" : "\n\n") + "[Doc " + std::to_string(index + 1) + "] ";
}

}

std::string bookmark_list(const Json& bookmarks) {
	std::string out;
	const std::size_t count = std::min(bookmarks.items().size(), kMaxBookmarks);
	for (std::size_t i = 0; i < count; ++i) {
		const Json& bookmark = bookmarks.items()[i];
		out = separated(out, i) + bookmark.at("title").as_string() + "\nURL: " + bookmark.at("url").as_string() + "\nCategories: " + joined(bookmark.at("categories"))
			+ "\nSummary: " + js::slice_units(bookmark.at("summary").as_string(), kSummaryUnits);
	}
	return out;
}

std::string single_bookmark(const Json& bookmark, std::string_view body) {
	return "Title: " + bookmark.at("title").as_string() + "\nURL: " + bookmark.at("url").as_string() + "\nCategories: " + joined(bookmark.at("categories"))
		+ "\nSummary: " + bookmark.at("summary").as_string() + "\n\nBody:\n" + js::slice_units(body, kBodyUnits);
}

std::string dig_sources(const Json& result) {
	const Json::Array& sources = result.at("sources").items();
	if (sources.empty()) return "";
	const std::string& overview = result.at("summary").as_string();
	std::string out;
	for (std::size_t i = 0; i < std::min(sources.size(), kMaxSources); ++i) {
		const Json& source = sources[i];
		out = separated(out, i) + source.at("title").as_string() + "\nURL: " + source.at("url").as_string() + "\nTopics: " + joined(source.at("topics"))
			+ "\nSnippet: " + source.at("snippet").as_string();
	}
	return (overview.empty() ? "" : "OVERVIEW: " + overview + "\n\n") + out;
}

}
