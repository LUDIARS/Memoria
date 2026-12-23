#include "dig/reply.hpp"

#include <cstddef>
#include <stdexcept>
#include <string_view>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm/reply_json.hpp"
#include "net/web_url.hpp"

namespace memoria::server::dig {

using portus::Json;

namespace {

constexpr std::size_t kShownReplyUnits = 400;
constexpr std::size_t kMaxTopics = 6;

Json parse(const std::string& reply, std::string_view what) {
	try {
		return llm::parse_fenced(reply);
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string(what) + ": " + error.what() + "\nRaw: " + js::slice_units(reply, kShownReplyUnits));
	}
}

bool is_web_address(std::string_view url) {
	return url.starts_with("https://") || url.starts_with("http://");
}

Json topics_of(const Json& topics) {
	Json out = Json::array();
	for (const Json& topic : topics.items()) {
		const std::string name(portus::ecma_trim(js::to_string(topic)));
		if (!name.empty() && out.items().size() < kMaxTopics) out.push_back(name);
	}
	return out;
}

}

Json read_preview(const std::string& reply) {
	const Json parsed = parse(reply, "preview parse");
	Json results = Json::array();
	for (const Json& item : js::property(parsed, "results").items()) {
		const std::string url = js::trimmed(js::property(item, "url"));
		std::string domain = js::trimmed(item.at("domain"));
		if (domain.empty()) domain = net::host_name_of(url);
		if (!is_web_address(url)) continue;
		results.push_back(Json::object({
			{ "title", js::trimmed(item.at("title")) }, { "url", url }, { "snippet", js::trimmed(item.at("snippet")) }, { "domain", std::move(domain) },
		}));
	}
	return Json::object({ { "ai_overview", js::trimmed(parsed.at("ai_overview")) }, { "results", std::move(results) } });
}

Json read_research(const std::string& reply) {
	const Json parsed = parse(reply, "Failed to parse claude output as JSON");
	const Json& found = js::property(parsed, "sources");
	if (!found.is_array()) throw std::runtime_error("claude output missing sources[]");
	Json sources = Json::array();
	std::size_t position = 0;
	for (const Json& item : found.items()) {
		++position;
		const std::string url = js::trimmed(js::property(item, "url"));
		if (!is_web_address(url)) continue;
		std::string title = js::trimmed(item.at("title"));
		if (title.empty()) title = "source-" + std::to_string(position);
		sources.push_back(Json::object({
			{ "url", url }, { "title", std::move(title) }, { "snippet", js::trimmed(item.at("snippet")) }, { "topics", topics_of(item.at("topics")) },
		}));
	}
	const Json& query = parsed.at("query");
	return Json::object({ { "query", query.is_null() ? "" : js::to_string(query) }, { "summary", js::trimmed(parsed.at("summary")) }, { "sources", std::move(sources) } });
}

}
