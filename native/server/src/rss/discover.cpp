// Domain: feed-ingestion
#include "rss/discover.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <set>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/utf8.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

namespace {

constexpr std::size_t kMaxTitleUnits = 200;
constexpr std::size_t kHeadUnits = 500;

bool is_feed(std::string_view body) {
	const std::string head = portus::to_lower(slice_units(body, kHeadUnits));
	constexpr std::array<std::string_view, 3> kRoots = { "<rss", "<feed", "<rdf" };
	return portus::ecma_trim(head).starts_with("<?xml") || std::ranges::any_of(kRoots, [&](std::string_view root) { return head.find(root) != std::string::npos; });
}

std::optional<std::string> feed_title(std::string_view body) {
	constexpr std::string_view kOpen = "<title";
	const std::string lower = portus::to_lower(body);
	const std::size_t tag = lower.find(kOpen);
	if (tag == std::string::npos) return std::nullopt;
	const std::size_t tag_end = lower.find('>', tag + kOpen.size());
	if (tag_end == std::string::npos) return std::nullopt;
	const std::size_t close = lower.find("</title>", tag_end + 1);
	if (close == std::string::npos) return std::nullopt;
	const std::string text = replace_all(replace_all(body.substr(tag_end + 1, close - tag_end - 1), "<![CDATA[", ""), "]]>", "");
	return slice_units(js::collapse_whitespace(text), kMaxTitleUnits);
}

//name と「=」の並びを tag から順に探し、その後ろ (空白は除く) を read に渡す。read が値を返したところで終わる。lower は tag を小文字にしたもの
template <class Read>
auto read_attribute(std::string_view tag, std::string_view lower, std::string_view name, Read read) -> decltype(read(tag, lower)) {
	const auto after_spaces = [&](std::size_t at) {
		while (const std::size_t space = js::whitespace_at(tag, at)) at += space;
		return at;
	};
	for (std::size_t found = lower.find(name); found != std::string_view::npos; found = lower.find(name, found + 1)) {
		const std::size_t equals = after_spaces(found + name.size());
		if (equals >= tag.size() || tag[equals] != '=') continue;
		const std::size_t value = after_spaces(equals + 1);
		if (auto result = read(tag.substr(value), lower.substr(value))) return result;
	}
	return {};
}

//名前の後ろが、引用符 (無くてもよい) と words のどれかで始まるか
template <std::size_t N>
bool has_value(std::string_view tag, std::string_view lower, std::string_view name, const std::array<std::string_view, N>& words) {
	return read_attribute(tag, lower, name, [&](std::string_view, std::string_view value) {
		if (value.starts_with('"') || value.starts_with('\'')) value.remove_prefix(1);
		return std::ranges::any_of(words, [&](std::string_view word) { return value.starts_with(word); });
	});
}

//min_length より短い値は、無いものとして次を探す
std::optional<std::string> quoted_value(std::string_view tag, std::string_view lower, std::string_view name, std::size_t min_length) {
	return read_attribute(tag, lower, name, [min_length](std::string_view value, std::string_view) -> std::optional<std::string> {
		if (!value.starts_with('"') && !value.starts_with('\'')) return std::nullopt;
		const std::size_t end = value.find_first_of("\"'", 1);
		if (end == std::string_view::npos || end - 1 < min_length) return std::nullopt;
		return std::string(value.substr(1, end - 1));
	});
}

bool is_word_char(char c) {
	return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

std::vector<FoundFeed> feed_links(std::string_view body, const net::WebUrl& site_url) {
	constexpr std::string_view kLink = "<link";
	const std::string lower = portus::to_lower(body);
	std::vector<FoundFeed> feeds;
	std::set<std::string> seen;
	std::size_t at = 0;
	for (std::size_t found = lower.find(kLink); found != std::string::npos; found = lower.find(kLink, at)) {
		at = found + kLink.size();
		if (at < lower.size() && is_word_char(lower[at])) continue;
		const std::size_t end = lower.find('>', at);
		if (end == std::string::npos) break;
		at = end + 1;
		const std::string_view tag = body.substr(found, at - found);
		const std::string_view lower_tag = std::string_view(lower).substr(found, at - found);
		if (!has_value(tag, lower_tag, "rel", std::array<std::string_view, 1>{ "alternate" })) continue;
		if (!has_value(tag, lower_tag, "type", std::array<std::string_view, 2>{ "application/rss+xml", "application/atom+xml" })) continue;
		const std::optional<std::string> href = quoted_value(tag, lower_tag, "href", 1);
		const std::optional<net::WebUrl> url = href ? net::resolve_web_url(*href, site_url) : std::nullopt;
		if (!url || !seen.insert(url->href()).second) continue;
		std::optional<std::string> title = quoted_value(tag, lower_tag, "title", 0);
		if (title && title->empty()) title.reset();
		if (title) title = slice_units(portus::ecma_trim(*title), kMaxTitleUnits);
		feeds.push_back({ url->href(), std::move(title) });
	}
	return feeds;
}

}

std::vector<FoundFeed> find_feeds(std::string_view body, const net::WebUrl& site_url) {
	if (is_feed(body)) return { { site_url.href(), feed_title(body) } };
	return feed_links(body, site_url);
}

}
