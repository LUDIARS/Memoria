// Domain: native-foundation
#include "html/open_graph.hpp"

#include <initializer_list>

#include <portus/text.hpp>

#include "html/page_parts.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::html {

namespace {

constexpr std::size_t kMaxTitle = 200;
constexpr std::size_t kMaxDescription = 400;

//先に書いたものほど優先
std::string first_content(const Document& page, std::initializer_list<MetaKey> keys) {
	for (const MetaKey& key : keys) {
		const std::string content = meta_content(page, key);
		if (const std::string_view trimmed = portus::ecma_trim(content); !trimmed.empty()) return std::string(trimmed);
	}
	return "";
}

}

OpenGraph read_open_graph(std::string_view html, const net::WebUrl& base) {
	const Document page = Document::parse(html);
	OpenGraph out;
	out.title = first_content(page, { { "property", "og:title" }, { "name", "twitter:title" } });
	if (out.title.empty()) out.title = title_text(page);
	out.title = js::slice_units(out.title, kMaxTitle);

	const std::string description = first_content(page, { { "property", "og:description" }, { "name", "twitter:description" }, { "name", "description" } });
	out.description = js::slice_units(js::collapse_whitespace(description), kMaxDescription);

	const std::string image = first_content(page, { { "property", "og:image" }, { "name", "twitter:image" }, { "name", "twitter:image:src" } });
	if (!image.empty()) {
		if (const auto url = net::resolve_web_url(image, base)) out.image = url->href();
	}

	out.site_name = first_content(page, { { "property", "og:site_name" }, { "name", "application-name" } });
	if (out.site_name.empty()) out.site_name = base.hostname;

	if (std::string type = first_content(page, { { "property", "og:type" } }); !type.empty()) out.type = std::move(type);
	return out;
}

}
