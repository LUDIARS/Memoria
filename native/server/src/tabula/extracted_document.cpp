// Domain: tabula-integration
#include "tabula/extracted_document.hpp"

#include <stdexcept>
#include <string_view>
#include <utility>

#include <portus/text.hpp>

#include "js/coerce.hpp"

namespace memoria::server::tabula {

using portus::Json;

namespace {

Json element(const char* type, const std::string& text) {
	return Json::object({ { "block_type", type }, { "text", text } });
}

//a ?? b
const Json& either(const Json& a, const Json& b) {
	return a.is_null() ? b : a;
}

//項目があれば写す
void copy_field(Json& to, const char* name, const Json& from, std::string_view key) {
	if (const Json* const value = from.find(key)) to.set(name, *value);
}

Json bookmark_element(const Json& block) {
	const Json& caption = block.at("caption");
	Json data = Json::object();
	copy_field(data, "bookmark_url", block, "url");
	if (const Json& title = either(block.at("title"), either(caption, block.at("url"))); !title.is_null()) data.set("title", title);
	data.set("summary", either(caption, ""));
	copy_field(data, "image", block, "image");
	return Json::object({ { "block_type", "bookmark_embed" }, { "text", "" }, { "data", std::move(data) } });
}

Json block_element(const Json& block) {
	if (js::property(block, "kind") == Json("bookmark")) return bookmark_element(block);
	if (!block.is_object() && !block.is_array()) throw std::runtime_error("Notion block must be an object");
	Json out = Json::object();
	copy_field(out, "block_type", block, "kind");
	out.set("text", "");
	copy_field(out, "text", block, "text");
	Json data = Json::object();
	for (const char* const key : { "checked", "indent", "lang" }) copy_field(data, key, block, key);
	out.set("data", std::move(data));
	return out;
}

}

bool has_text(const Json& message) {
	return !portus::ecma_trim(js::property(message, "text").as_string()).empty();
}

Document chat_document(const ChatExtract& chat) {
	Document document;
	document.title = chat.title.empty() ? chat.source + " chat" : chat.title;
	document.kind = "chat";
	document.tags.push_back(chat.source);
	document.source_kind = "chat";
	document.source_ref = js::truthy(chat.conversation_id) ? chat.conversation_id : chat.url;
	document.elements.push_back(element("quote", "Source: " + chat.source + "\nURL: " + js::to_string(chat.url) + (js::truthy(chat.memo) ? "\n" + js::to_string(chat.memo) : "")));
	for (const Json& message : chat.messages.items()) {
		if (!has_text(message)) continue;
		Json speaker = Json::object({ { "block_type", "heading_3" } });
		copy_field(speaker, "text", message, "role");
		document.elements.push_back(std::move(speaker));
		document.elements.push_back(element("text", message.at("text").as_string()));
	}
	return document;
}

Document notion_document(const NotionExtract& page) {
	Document document;
	document.title = page.title;
	document.tags.push_back("notion");
	document.source_kind = "notion";
	document.source_ref = js::truthy(page.page_id) ? page.page_id : Json(page.url);
	if (js::truthy(page.memo)) document.elements.push_back(Json::object({ { "block_type", "quote" }, { "text", page.memo } }));
	for (const Json& block : page.blocks.items()) document.elements.push_back(block_element(block));
	return document;
}

}
