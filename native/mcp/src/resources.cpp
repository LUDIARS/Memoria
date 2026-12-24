// Domain: plugin-framework
#include "resources.hpp"

#include <array>
#include <string_view>

#include <lapilli/url.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::mcp {

using portus::Json;

namespace {

constexpr std::string_view kBookmarkAddress = "memoria://bookmark/";
constexpr const char* kMarkdown = "text/markdown";
constexpr std::size_t kMaxHtmlUnits = 20'000;

struct Prompt {
	const char* name;
	const char* title;
	const char* description;
	const char* text;
};

constexpr std::array<Prompt, 2> kPrompts = { {
	{ "review-todays-unsaved", "Review today's unsaved visits", "Walk through pages the user accessed today but didn't save, suggesting which to keep.",
		"Use the get_unsaved_visits tool with days=1, then summarise what you see, group by domain, and suggest which 5 to keep. Use save_url for any I confirm." },
	{ "summarise-recent", "Summarise recent saves", "Give a short briefing of the latest N bookmarks the user added.",
		"Call recent_bookmarks with limit=10, then write a 5-bullet briefing: what topics am I currently exploring, which categories are recurring, anything that looks redundant." },
} };

//`${owner[key]}`
std::string shown(const Json& owner, const char* key) {
	const Json* const value = owner.find(key);
	return value ? server::js::to_string(*value) : "undefined";
}

std::string shown_or(const Json& owner, const char* key, const char* fallback) {
	return owner.at(key).is_null() ? fallback : server::js::to_string(owner.at(key));
}

std::string text_or(const Json& owner, const char* key, const char* fallback) {
	return server::js::truthy(owner.at(key)) ? server::js::to_string(owner.at(key)) : fallback;
}

std::string join(const Json& values) {
	std::string out;
	for (const Json& value : values.items()) out += (out.empty() ? "" : ", ") + server::js::to_string(value);
	return out;
}

std::string saved_html(const MemoriaClient& memoria, const std::string& path) {
	try {
		return server::js::slice_units(memoria.get_text(path + "/html"), kMaxHtmlUnits);
	} catch (const std::exception&) {
		return "";		//本文を残していないしおりもある
	}
}

std::string bookmark_markdown(const MemoriaClient& memoria, const std::string& id) {
	const std::string path = "/api/bookmarks/" + id;
	const Json bookmark = memoria.get(path);
	const std::string categories = join(bookmark.at("categories"));
	return "# " + shown(bookmark, "title") + "\n\n<" + shown(bookmark, "url") + ">\n\n**Categories:** " + (categories.empty() ? "-" : categories) + "\n**Saved:** " + shown(bookmark, "created_at")
		+ "\n**Last accessed:** " + shown_or(bookmark, "last_accessed_at", "-") + "\n**Access count:** " + shown_or(bookmark, "access_count", "0")
		+ "\n\n## Summary\n" + text_or(bookmark, "summary", "_(no summary)_") + "\n\n## Memo\n" + text_or(bookmark, "memo", "_(empty)_")
		+ "\n\n## Saved HTML (excerpt)\n```html\n" + saved_html(memoria, path) + "\n```";
}

}

Json resource_templates() {
	return Json::array({ Json::object({
		{ "name", "bookmark" }, { "uriTemplate", "memoria://bookmark/{id}" }, { "title", "Memoria bookmark" },
		{ "description", "Reference a single bookmark by id. Returns a Markdown rendering of title, url, categories, summary, memo, and saved HTML." }, { "mimeType", kMarkdown },
	}) });
}

Json prompts() {
	Json out = Json::array();
	for (const Prompt& prompt : kPrompts) out.push_back(Json::object({ { "name", prompt.name }, { "title", prompt.title }, { "description", prompt.description } }));
	return out;
}

std::optional<Json> read_resource(const MemoriaClient& memoria, const std::string& address) {
	const std::optional<lapilli::url::Url> url = lapilli::url::parse(address);
	const std::string href = url ? url->href() : address;
	if (!href.starts_with(kBookmarkAddress)) return std::nullopt;
	const std::string id = href.substr(kBookmarkAddress.size());
	if (id.empty() || id.find_first_of("/,") != std::string::npos) return std::nullopt;
	return Json::object({ { "contents", Json::array({ Json::object({ { "uri", href }, { "mimeType", kMarkdown }, { "text", bookmark_markdown(memoria, id) } }) }) } });
}

std::optional<Json> read_prompt(const std::string& name) {
	for (const Prompt& prompt : kPrompts) {
		if (name != prompt.name) continue;
		return Json::object({ { "messages", Json::array({ Json::object({ { "role", "user" }, { "content", Json::object({ { "type", "text" }, { "text", prompt.text } }) } }) }) } });
	}
	return std::nullopt;
}

}
