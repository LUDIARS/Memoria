// Domain: web-frontend
#include "ui/ai/article_place.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include <lapilli/url.hpp>

#include "ui/page_slice.hpp"

namespace memoria::server::ui::ai_screen {

using lapilli::url::QueryList;

namespace {

constexpr std::size_t kMaxTags = 20;		//番地に書ける分だけ受ける

void add_filled(QueryList& query, std::string_view name, const std::string& value) {
	if (!value.empty()) query.emplace_back(name, value);
}

std::string with_filters(const ArticlePlace& place, const char* path, QueryList query) {
	add_filled(query, "from", place.from);
	add_filled(query, "to", place.to);
	for (const std::string& tag : place.tags) query.emplace_back("tag", tag);
	return query.empty() ? path : std::string(path) + "?" + lapilli::url::serialize_query(query);
}

}

ArticlePlace ArticlePlace::read(const Visit& visit) {
	ArticlePlace place{ .from = visit.query("from"), .to = visit.query("to"), .tags = {}, .opened = visit.query("open"), .tag_search = visit.query("find"), .offset = offset_of(visit.query("offset")) };
	for (std::string& tag : lapilli::url::query_get_all(lapilli::url::parse_query(visit.request().raw_query), "tag")) {
		if (!tag.empty() && !place.has_tag(tag) && place.tags.size() < kMaxTags) place.tags.push_back(std::move(tag));
	}
	return place;
}

bool ArticlePlace::has_tag(const std::string& tag) const {
	return std::ranges::find(tags, tag) != tags.end();
}

std::string ArticlePlace::address() const {
	QueryList query;
	add_filled(query, "open", opened);
	add_filled(query, "find", tag_search);
	if (offset > 0) query.emplace_back("offset", std::to_string(offset));
	return with_filters(*this, kArticlePath, std::move(query));
}

std::string ArticlePlace::api_address() const {
	return with_filters(*this, "/api/ai/articles", { { "limit", "200" } });
}

ArticlePlace ArticlePlace::with_tag(const std::string& tag) const {
	ArticlePlace place = without_tag(tag);
	place.tags.push_back(tag);
	return place;
}

ArticlePlace ArticlePlace::without_tag(const std::string& tag) const {
	ArticlePlace place = with_opened("");
	std::erase(place.tags, tag);
	return place;
}

ArticlePlace ArticlePlace::with_opened(std::string id) const {
	ArticlePlace place = *this;
	place.opened = std::move(id);
	place.tag_search.clear();
	place.offset = 0;
	return place;
}

ArticlePlace ArticlePlace::with_offset(std::size_t next) const {
	ArticlePlace place = with_opened("");
	place.offset = next;
	return place;
}

}
