// Domain: release-watch
#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#include <portus/text.hpp>

#include "js/date_parse.hpp"
#include "js/text.hpp"
#include "net/web_url.hpp"
#include "release_watch/fetch_releases.hpp"
#include "release_watch/text.hpp"
#include "xml/loose_parser.hpp"

namespace memoria::server::release_watch {

using xml::Node;

namespace {

//これより短い説明は題名の言い換え (Unity の LTS など) とみなして、説明のページを読みに行く
constexpr std::size_t kStubBodyUnits = 120;
//1 件ごとに通信が要るので、新しいほうの数件だけ
constexpr std::size_t kMaxFilledReleases = 3;
constexpr std::size_t kMaxNotesBytes = 2 * 1024 * 1024;

const std::string& text_of(const Node& node) {
	const std::string* const link = node.attribute("href");
	return node.text().empty() && link ? *link : node.text();
}

//その名前の最初の子の文。無ければ空
std::string text_of(const Node& node, std::string_view name) {
	const std::vector<Node>& found = node.all(name);
	return found.empty() ? "" : text_of(found.front());
}

template <std::size_t N>
std::string first_text(const Node& node, const std::array<std::string_view, N>& names) {
	for (const std::string_view name : names) {
		if (std::string text = text_of(node, name); !text.empty()) return text;
	}
	return "";
}

std::string atom_link(const Node& entry) {
	const std::vector<Node>& links = entry.all("link");
	const Node* first = nullptr;
	for (const Node& link : links) {
		if (!link.has_parts()) continue;
		const std::string* const rel = link.attribute("rel");
		if (!rel || rel->empty() || *rel == "alternate") return text_of(link);
		if (!first) first = &link;
	}
	if (first) return text_of(*first);
	return links.empty() ? "" : text_of(links.front());
}

std::optional<std::string> to_iso(const std::string& text) {
	const std::optional<std::int64_t> at = js::parse_date(text);
	return at ? std::optional(js::iso_string(static_cast<double>(*at))) : std::nullopt;
}

bool is_web_url(const std::string& text) {
	const std::optional<net::WebUrl> url = net::parse_web_url(text);
	return url && net::is_http(*url);
}

bool looks_like_html(std::string_view text) {
	return contains_word(text, "<html") || contains_word(text, "<body") || contains_word(text, "<div");
}

std::string trimmed(const std::string& text) {
	return std::string(portus::ecma_trim(text));
}

//説明が短ければ、説明のページか記事のページの本文に替える。取れなければそのまま
void fill_body(const FetchDeps& deps, FeedRelease& item) {
	std::string& body = item.release.body;
	if (portus::utf16_length(body) > kStubBodyUnits) return;
	const std::string& page = is_web_url(item.notes_link) ? item.notes_link : item.release.url;
	if (!is_web_url(page)) return;
	net::PublicFetchOptions options;
	options.accept = "text/markdown,text/plain,text/html;q=0.9,*/*;q=0.5";
	options.max_bytes = kMaxNotesBytes;
	options.cancel = deps.stop;
	try {
		const std::string text = net::fetch_public_text(page, options, deps.network).text;
		const std::string found = looks_like_html(text) ? strip_html(text) : trimmed(text);
		if (portus::utf16_length(found) > portus::utf16_length(body)) body = js::slice_units(found, kMaxBodyUnits);
	} catch (const std::exception&) {
		if (runtime::is_stopped(deps.stop)) throw runtime::Stopped{};
	}
}

//名前の要素があって、空ではないか
bool is_present(const std::vector<Node>& nodes) {
	return nodes.size() > 1 || (nodes.size() == 1 && (nodes.front().has_parts() || !nodes.front().text().empty()));
}

}

std::vector<FeedRelease> read_feed(const Source& source, std::string_view xml) {
	Node root;
	try {
		root = xml::parse_loose(xml);
	} catch (const std::runtime_error&) {
		throw std::runtime_error("feed is not valid XML");
	}
	const bool is_rss = is_present(root.all("rss"));
	if (!is_rss && !is_present(root.all("feed"))) throw std::runtime_error("feed is neither RSS nor Atom");
	const Node* const outer = root.only(is_rss ? "rss" : "feed");
	const Node* const list = outer && is_rss ? outer->only("channel") : outer;
	const VersionFilter filter(source);
	std::vector<FeedRelease> out;
	if (!list) return out;
	for (const Node& item : list->all(is_rss ? "item" : "entry")) {
		if (!item.has_parts()) continue;
		const std::string title = trimmed(text_of(item, "title"));
		if (title.empty() || !filter.accepts(title)) continue;
		const std::string link = is_rss ? text_of(item, "link") : atom_link(item);
		const std::string published = first_text(item, std::array<std::string_view, 4>{ "pubDate", "published", "updated", "date" });
		const std::string body = first_text(item, std::array<std::string_view, 4>{ "encoded", "content", "description", "summary" });
		out.push_back({ { title, link.empty() ? source.url : link, to_iso(published), js::slice_units(strip_html(body), kMaxBodyUnits) }, trimmed(text_of(item, "releaseNotesLink")) });
	}
	return out;
}

std::vector<Release> fetch_feed_releases(const FetchDeps& deps, const Source& source, std::size_t limit) {
	net::PublicFetchOptions options;
	options.accept = "application/rss+xml,application/atom+xml,application/xml;q=0.9,*/*;q=0.5";
	options.cancel = deps.stop;
	std::vector<FeedRelease> items = read_feed(source, net::fetch_public_text(source.url, options, deps.network).text);
	std::vector<Release> out;
	for (std::size_t i = 0; i < std::min(items.size(), limit); ++i) {
		if (i < kMaxFilledReleases) fill_body(deps, items[i]);
		out.push_back(std::move(items[i].release));
	}
	return out;
}

}
