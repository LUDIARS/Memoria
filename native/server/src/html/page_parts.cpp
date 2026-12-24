// Domain: native-foundation
#include "html/page_parts.hpp"

#include <algorithm>

#include "js/utf8.hpp"

namespace memoria::server::html {

namespace {

constexpr std::string_view kUnseenNames[] = { "script", "style", "noscript", "svg", "iframe", "link", "meta" };

}

std::string meta_content(const Document& page, const MetaKey& key) {
	const Document::NodeId meta = page.find_element([&](Document::NodeId id) {
		return page.is_named(id, "meta") && page.attribute(id, key.attribute) == key.value;
	});
	return meta == Document::kNone ? "" : page.attribute(meta, "content").value_or("");
}

std::string title_text(const Document& page) {
	const Document::NodeId title = page.find_element([&](Document::NodeId id) { return page.is_named(id, "title"); });
	return title == Document::kNone ? "" : js::collapse_whitespace(page.text(title));
}

std::string visible_text(const Document& page) {
	return page.text_without(Document::kRoot, [&](Document::NodeId id) {
		return std::ranges::any_of(kUnseenNames, [&](std::string_view name) { return page.is_named(id, name); });
	});
}

}
