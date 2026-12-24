// Domain: feed-ingestion
#include "rss/parse_feed.hpp"

#include <array>
#include <stdexcept>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/date_parse.hpp"
#include "net/web_url.hpp"
#include "rss/text.hpp"
#include "xml/loose_parser.hpp"

namespace memoria::server::rss {

using portus::Json;
using xml::Node;

namespace {

constexpr std::size_t kMaxSummaryUnits = 400;
constexpr std::size_t kMaxGuidUnits = 400;
constexpr const char* kUntitled = "(無題)";

//その名前の子の文。いくつもあるときは、どれとも決めずに空にする (Node 版と同じ)
std::string text_of(const Node& node, std::string_view name) {
	const Node* child = node.only(name);
	return child ? child->text() : "";
}

//names の順に見て、最初の空でない文
template <std::size_t N>
std::string first_text(const Node& node, const std::array<std::string_view, N>& names) {
	for (const std::string_view name : names) {
		if (std::string text = text_of(node, name); !text.empty()) return text;
	}
	return "";
}

std::string trimmed(const std::string& text) {
	return std::string(portus::ecma_trim(text));
}

std::optional<std::string> non_empty(std::string text) {
	return text.empty() ? std::nullopt : std::optional(std::move(text));
}

std::optional<std::string> to_iso(const std::string& text) {
	const std::optional<std::int64_t> at = js::parse_date(text);
	return at ? std::optional(js::iso_string(static_cast<double>(*at))) : std::nullopt;
}

std::string title_of(const Node& node) {
	return non_empty(strip_html(text_of(node, "title"))).value_or(kUntitled);
}

std::optional<std::string> summary_of(const std::string& html) {
	return html.empty() ? std::nullopt : std::optional(clip(strip_html(html), kMaxSummaryUnits));
}

std::optional<std::string> image_of(const Node& node, const std::string& summary_html) {
	for (const std::string_view name : { "enclosure", "content", "thumbnail" }) {
		for (const Node& media : node.all(name)) {
			const std::string* url = media.attribute("url");
			if (url && net::has_web_scheme(*url)) return *url;
		}
	}
	if (std::string picture = text_of(node, "picture"); net::has_web_scheme(picture)) return picture;
	return first_image(summary_html);
}

//Google トレンドの項目に付く、検索数と関連する記事。どちらも無ければ null
Json trend_meta(const Node& item) {
	Json meta;
	if (const std::string traffic = trimmed(text_of(item, "approx_traffic")); !traffic.empty()) meta.set("approx_traffic", traffic);
	Json news = Json::array();
	for (const Node& entry : item.all("news_item")) {
		if (!entry.has_parts()) continue;
		news.push_back(Json::object({
			{ "title", strip_html(text_of(entry, "news_item_title")) },
			{ "url", decode_entities(trimmed(text_of(entry, "news_item_url"))) },
			{ "source", strip_html(text_of(entry, "news_item_source")) },
		}));
	}
	if (!news.items().empty()) meta.set("news", std::move(news));
	return meta;
}

FeedArticle from_rss_item(const Node& item) {
	const std::string link = decode_entities(trimmed(text_of(item, "link")));
	const std::string summary_html = first_text(item, std::array<std::string_view, 3>{ "description", "encoded", "summary" });
	FeedArticle article;
	article.title = title_of(item);
	article.summary = summary_of(summary_html);
	article.author = non_empty(strip_html(first_text(item, std::array<std::string_view, 2>{ "creator", "author" })));
	article.published_at = to_iso(first_text(item, std::array<std::string_view, 3>{ "pubDate", "date", "published" }));
	article.meta = trend_meta(item);
	article.image_url = image_of(item, summary_html);
	article.url = link;
	article.guid = trimmed(text_of(item, "guid"));
	if (!article.meta.is_null()) {
		//トレンドの項目は番号も自分のリンクも持たないことがあるので、言葉そのもので見分け、関連する記事か検索へ飛ばす
		if (article.guid.empty()) article.guid = "trend:" + article.title;
		const Json* news = article.meta.find("news");
		const std::string related = news ? news->items().front().at("url").as_string() : "";
		if (!related.empty()) article.url = related;
		else if (link.empty()) article.url = "https://www.google.com/search?q=" + portus::percent_encode_component(article.title);
	} else if (article.guid.empty()) {
		article.guid = link.empty() ? article.title + "|" + text_of(item, "pubDate") : link;
	}
	article.guid = slice_units(article.guid, kMaxGuidUnits);
	return article;
}

//Atom の <link> から、記事のページを指すもの
std::string atom_link(const Node& node) {
	const std::vector<Node>& links = node.all("link");
	for (const Node& link : links) {
		const std::string* rel = link.attribute("rel");
		if (const std::string* href = link.attribute("href"); href && (!rel || *rel == "alternate")) return *href;
	}
	for (const Node& link : links) {
		if (const std::string* href = link.attribute("href")) return *href;
		if (!link.has_parts()) return link.text();
	}
	return "";
}

FeedArticle from_atom_entry(const Node& entry) {
	const std::string summary_html = first_text(entry, std::array<std::string_view, 2>{ "summary", "content" });
	const std::vector<Node>& authors = entry.all("author");
	FeedArticle article;
	article.url = decode_entities(trimmed(atom_link(entry)));
	article.title = title_of(entry);
	const std::string id = text_of(entry, "id");
	article.guid = slice_units(!id.empty() ? id : !article.url.empty() ? article.url : article.title, kMaxGuidUnits);
	article.summary = summary_of(summary_html);
	if (!authors.empty()) article.author = non_empty(strip_html(text_of(authors.front(), "name")));
	article.published_at = to_iso(first_text(entry, std::array<std::string_view, 2>{ "published", "updated" }));
	article.image_url = image_of(entry, summary_html);
	return article;
}

std::vector<FeedArticle> read_articles(const std::vector<Node>& nodes, FeedArticle (*read)(const Node&)) {
	std::vector<FeedArticle> articles;
	for (const Node& node : nodes) {
		if (node.has_parts()) articles.push_back(read(node));
	}
	return articles;
}

void describe(ParsedFeed& feed, const Node& channel, std::string site_url, std::string_view description) {
	feed.title = non_empty(strip_html(text_of(channel, "title")));
	feed.site_url = non_empty(trimmed(site_url));
	feed.description = non_empty(strip_html(text_of(channel, description)));
}

//子を持つ、ただ 1 つの要素
const Node* section(const Node& node, std::string_view name) {
	const Node* found = node.only(name);
	return found && found->has_parts() ? found : nullptr;
}

}

ParsedFeed parse_feed(std::string_view xml) {
	const Node root = xml::parse_loose(xml);
	ParsedFeed feed;
	const Node* rss = section(root, "rss");
	if (const Node* channel = rss ? section(*rss, "channel") : nullptr) {
		feed.articles = read_articles(channel->all("item"), from_rss_item);
		describe(feed, *channel, text_of(*channel, "link"), "description");
	} else if (const Node* atom = section(root, "feed")) {
		feed.articles = read_articles(atom->all("entry"), from_atom_entry);
		describe(feed, *atom, atom_link(*atom), "subtitle");
	} else if (const Node* rdf = section(root, "RDF")) {		//RSS 1.0 では、記事は <channel> の外に並ぶ
		feed.articles = read_articles(rdf->all("item"), from_rss_item);
		if (const Node* about = section(*rdf, "channel")) describe(feed, *about, text_of(*about, "link"), "description");
	} else {
		throw std::runtime_error("対応していないフィード形式です (RSS/Atom/RDF のいずれでもありません)");
	}
	return feed;
}

}
