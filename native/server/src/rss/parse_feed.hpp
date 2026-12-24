// Domain: feed-ingestion
#pragma once
//RSS 2.0・Atom・RDF (RSS 1.0)・Google トレンドの XML を、同じ形の記事の並びにする (server/rss/parse.ts)
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::rss {

struct FeedArticle {
	std::string guid;		//同じフィードの中で記事を見分ける印
	std::string url;
	std::string title;
	std::optional<std::string> summary;
	std::optional<std::string> author;
	std::optional<std::string> image_url;
	std::optional<std::string> published_at;		//ISO の形
	portus::Json meta;		//Google トレンドの検索数と関連する記事。ほかは null
};

struct ParsedFeed {
	std::optional<std::string> title;
	std::optional<std::string> site_url;
	std::optional<std::string> description;
	std::vector<FeedArticle> articles;
};

//xml は妥当な UTF-8。読めなければ std::runtime_error (画面の「取得の失敗」に出る)
[[nodiscard]] ParsedFeed parse_feed(std::string_view xml);

}
