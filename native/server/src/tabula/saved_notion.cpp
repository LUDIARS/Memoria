// Domain: tabula-integration
//保存した Notion のページ (server/parsers/notion.ts)
#include <cstddef>
#include <utility>

#include <portus/text.hpp>

#include "html/document.hpp"
#include "net/web_url.hpp"
#include "tabula/saved_page.hpp"

namespace memoria::server::tabula {

using html::Document;
using portus::Json;
using NodeId = Document::NodeId;

namespace {

std::string trimmed_text(const Document& page, NodeId element) {
	return element == Document::kNone ? "" : std::string(portus::ecma_trim(page.text(element)));
}

std::string title_of(const Document& page) {
	NodeId title = page.find_element([&](NodeId element) { return page.is_named(element, "h1") && page.has_class(element, "notion-page-title-text"); });
	if (title == Document::kNone) title = page.find_element([&](NodeId element) { return page.attribute(element, "placeholder") == "Untitled"; });
	if (title == Document::kNone) title = page.find_element([&](NodeId element) { return page.is_named(element, "title"); });
	return trimmed_text(page, title);
}

NodeId body_of(const Document& page) {
	NodeId body = page.find_element([&](NodeId element) { return page.has_class(element, "notion-page-content"); });
	if (body == Document::kNone) body = page.find_element([&](NodeId element) { return page.is_named(element, "main"); });
	return body == Document::kNone ? Document::kRoot : body;
}

//class のどこかに fragment を含む最初の子孫。Notion の class には版ごとの印が付くため
NodeId find_by_class_part(const Document& page, NodeId block, std::string_view fragment) {
	return page.find_in(block, [&](NodeId element) { return page.attribute(element, "class").value_or("").contains(fragment); });
}

std::string attribute_of(const Document& page, NodeId element, std::string_view name) {
	return element == Document::kNone ? "" : page.attribute(element, name).value_or("");
}

//URL の無いものは null
Json bookmark_block(const Document& page, NodeId block) {
	const NodeId link = page.find_in(block, [&](NodeId element) { return page.is_named(element, "a") && page.attribute(element, "href"); });
	const std::string url = attribute_of(page, link, "href");
	if (url.empty()) return {};
	const NodeId image = page.find_in(block, [&](NodeId element) { return page.is_named(element, "img"); });
	return Json::object({
		{ "kind", "bookmark" }, { "url", url }, { "title", trimmed_text(page, find_by_class_part(page, block, "bookmark-title")) },
		{ "caption", trimmed_text(page, find_by_class_part(page, block, "bookmark-description")) }, { "image", attribute_of(page, image, "src") },
	});
}

bool is_checked(const Document& page, NodeId block) {
	const NodeId box = page.find_in(block, [&](NodeId element) { return page.is_named(element, "input") && page.attribute(element, "type") == "checkbox"; });
	return box != Document::kNone && page.attribute(box, "checked").has_value();
}

struct BlockClass {
	std::string_view class_part;
	const char* kind;
};
//上から順に見る
constexpr BlockClass kTextBlocks[] = {
	{ "notion-header-block", "heading_1" }, { "notion-sub_header-block", "heading_2" }, { "notion-sub_sub_header-block", "heading_3" }, { "notion-quote-block", "quote" },
	{ "notion-bulleted_list-block", "bullet_list" }, { "notion-numbered_list-block", "numbered_list" }, { "notion-code-block", "code" }, { "notion-text-block", "text" }, { "notion-to_do-block", "todo" },
};

//読まないブロックは null
Json read_block(const Document& page, NodeId block) {
	const std::string classes = page.attribute(block, "class").value_or("");
	if (classes.contains("notion-bookmark-block")) return bookmark_block(page, block);
	if (classes.contains("notion-divider-block")) return Json::object({ { "kind", "divider" } });
	const NodeId editable = page.find_in(block, [&](NodeId element) { return page.attribute(element, "contenteditable") == "true"; });
	const std::string text = trimmed_text(page, editable == Document::kNone ? block : editable);
	for (const BlockClass& known : kTextBlocks) {
		if (!classes.contains(known.class_part)) continue;
		if (text.empty()) return {};
		Json out = Json::object({ { "kind", known.kind }, { "text", text } });
		if (out.at("kind") == Json("todo")) out.set("checked", is_checked(page, block));
		return out;
	}
	return {};
}

bool is_hex_digit(char one) {
	return (one >= '0' && one <= '9') || (one >= 'a' && one <= 'f') || (one >= 'A' && one <= 'F');
}

}

bool is_notion_url(std::string_view url) {
	const std::string host = net::host_name_of(url);
	return host.ends_with("notion.so") || host.ends_with("notion.site");
}

std::optional<std::string> notion_page_id(std::string_view url) {
	constexpr std::size_t kIdLength = 32;
	std::size_t start = 0;
	for (std::size_t at = 0; at < url.size(); ++at) {
		if (!is_hex_digit(url[at])) start = at + 1;
		else if (at + 1 - start == kIdLength) return std::string(url.substr(start, kIdLength));
	}
	return std::nullopt;
}

SavedPage read_notion_page(std::string_view html) {
	const Document page = Document::parse(html);
	SavedPage out;
	out.title = title_of(page);
	for (const NodeId block : page.find_all_in(body_of(page), [&](NodeId element) { return page.attribute(element, "data-block-id").has_value(); })) {
		if (Json read = read_block(page, block); !read.is_null()) out.parts.push_back(std::move(read));
	}
	return out;
}

}
