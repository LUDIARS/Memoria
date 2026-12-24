// Domain: tabula-integration
#include "tabula/bookmark_document.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

#include "html/document.hpp"
#include "js/text.hpp"

namespace memoria::server::tabula {

using portus::Json;
using NodeId = html::Document::NodeId;
//この名前空間の Document は Tabula の文書
using Page = html::Document;

namespace {

//Tabula は本文を Markdown として読むので、記号をそのまま見せる形にする
std::string plain(std::string_view text) {
	constexpr std::string_view kMarks = "\\`*_{}[]()#+.!|~-";
	std::string out;
	for (const char one : text) {
		if (one == '&') out += "&amp;";
		else if (one == '<') out += "&lt;";
		else if (one == '>') out += "&gt;";
		else if (kMarks.contains(one)) (out += '\\') += one;
		else out += one;
	}
	return out;
}

std::string readable_text(const std::string& html) {
	const Page page = Page::parse(html);
	const auto is_dropped = [&](NodeId element) {
		constexpr std::string_view kDropped[] = { "script", "style", "noscript", "template", "iframe", "object", "form" };
		return std::ranges::any_of(kDropped, [&](std::string_view name) { return page.is_named(element, name); });
	};
	NodeId body = Page::kNone;
	for (const std::string_view name : { "article", "main", "body" }) {
		if (body == Page::kNone) body = page.find_element([&](NodeId element) { return page.is_named(element, name) && !is_dropped(element) && !page.is_inside(element, is_dropped); });
	}
	return page.structured_text(body == Page::kNone ? Page::kRoot : body, is_dropped);
}

Json element(const char* type, const std::string& text) {
	return Json::object({ { "block_type", type }, { "text", text } });
}

}

Document bookmark_document(const Json& bookmark, const std::string& html) {
	constexpr std::size_t kMaxTitleUnits = 200;
	const std::string& url = bookmark.at("url").as_string();
	const std::string& title = bookmark.at("title").as_string();
	const std::string& memo = bookmark.at("memo").as_string();
	const std::string& summary = bookmark.at("summary").as_string();
	const std::string text = plain(readable_text(html));
	Document document;
	document.title = js::slice_units(title, kMaxTitleUnits);
	document.kind = "bookmark";
	document.tags.push_back("bookmark");
	document.source_kind = "bookmark";
	document.source_ref = url;
	document.bookmark_url = url;
	document.elements.push_back(Json::object({ { "block_type", "bookmark_embed" }, { "text", "" }, { "data", Json::object({ { "bookmark_url", url }, { "title", title } }) } }));
	if (!memo.empty()) document.elements.push_back(element("quote", plain(memo)));
	if (!summary.empty()) document.elements.push_back(element("text", plain(summary)));
	document.elements.push_back(element("text", text.empty() ? "保存HTMLを参照してください。" : text));
	document.snapshot_html = html;
	return document;
}

}
