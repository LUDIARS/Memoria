// Domain: memo-and-diary
#include "bookmarks/share_routes.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <utility>

#include <lapilli/url.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "js/utf8.hpp"

namespace memoria::server::bookmarks {

namespace {

constexpr int kSeeOther = 303;
constexpr std::string_view kTrailingMarks = ".,;:!?)]";		//文の中の URL に続く記号

//lower の from から後ろの、最初の "http://" か "https://" の位置
std::size_t find_http(std::string_view lower, std::size_t from = 0) {
	return std::min(lower.find("http://", from), lower.find("https://", from));
}

//文の中の最初の URL
std::optional<std::string> url_in_text(std::string_view text) {
	const std::string lower = portus::to_lower(text);
	for (std::size_t start = find_http(lower); start != std::string::npos; start = find_http(lower, start + 1)) {
		const std::size_t scheme_end = lower.find("://", start) + 3;
		std::size_t end = scheme_end;
		while (end < text.size() && js::whitespace_at(text, end) == 0) end += js::char_at(text, end).bytes;
		if (end == scheme_end) continue;
		std::string_view url = text.substr(start, end - start);
		while (!url.empty() && kTrailingMarks.find(url.back()) != std::string_view::npos) url.remove_suffix(1);
		return std::string(url);
	}
	return std::nullopt;
}

//url があればそれを、無ければ text・title の中から探す (アプリによって入れる所が違う)
std::optional<std::string> shared_url(std::string_view raw_query) {
	const lapilli::url::QueryList query = lapilli::url::parse_query(raw_query);
	const auto value = [&](std::string_view name) { return std::string(portus::ecma_trim(lapilli::url::query_get(query, name).value_or(""))); };
	const std::string direct = value("url");
	if (find_http(portus::to_lower(direct)) == 0) return direct;
	for (const char* name : { "text", "title" }) {
		if (auto found = url_in_text(value(name))) return found;
	}
	return std::nullopt;
}

portus::Reply see_other(std::string location) {
	portus::Reply reply = http::text_reply("", kSeeOther);
	http::set_header(reply, "location", std::move(location));
	return reply;
}

}

http::Routes share_routes(std::function<void(std::string url)> save_later) {
	return { portus::RouteDef("GET", "/share", [save_later = std::move(save_later)](portus::RequestContext& ctx) {
		const std::optional<std::string> url = shared_url(ctx.raw_query);
		if (!url) return see_other("/?share=invalid");
		save_later(*url);
		return see_other("/?share=ok&u=" + lapilli::url::encode_uri_component(*url));
	}) };
}

}
