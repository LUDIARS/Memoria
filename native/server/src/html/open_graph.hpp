// Domain: native-foundation
#pragma once
//ページの題名・説明・絵。リンクカードに使う (server/url-preview.ts の parseOgFromHtml)
#include <optional>
#include <string>
#include <string_view>

#include "net/web_url.hpp"

namespace memoria::server::html {

struct OpenGraph {
	std::string title;
	std::string description;
	std::optional<std::string> image;		//絶対 URL
	std::string site_name;
	std::optional<std::string> type;
};

//base は、相対の URL を絶対にするための、そのページの URL
[[nodiscard]] OpenGraph read_open_graph(std::string_view html, const net::WebUrl& base);

}
