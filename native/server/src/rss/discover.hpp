// Domain: feed-ingestion
#pragma once
//サイトの URL から、登録できるフィードを探す (server/rss/sources.ts の discoverFeeds と discovery-markup.ts)
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "net/web_url.hpp"

namespace memoria::server::rss {

struct FoundFeed {
	std::string url;
	std::optional<std::string> title;
};

//site_url で取れた body がフィードそのものならそれ、HTML ならページに書かれた <link rel="alternate"> の RSS と Atom
[[nodiscard]] std::vector<FoundFeed> find_feeds(std::string_view body, const net::WebUrl& site_url);

}
