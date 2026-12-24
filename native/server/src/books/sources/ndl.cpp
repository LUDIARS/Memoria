// Domain: books
#include "books/sources/ndl.hpp"

#include <algorithm>

#include <lapilli/url.hpp>
#include <portus/util.hpp>

#include "books/names.hpp"
#include "net/known_service.hpp"
#include "xml/loose_parser.hpp"

namespace memoria::server::books {

using xml::Node;

namespace {

//その名前の子の文。いくつもあれば先頭 (<title> と <dc:title> は同じ名前になる)
std::string text_of(const Node& item, std::string_view name) {
	const std::vector<Node>& nodes = item.all(name);
	return nodes.empty() ? "" : nodes.front().text();
}

std::optional<std::string> non_empty(std::string text) {
	return text.empty() ? std::nullopt : std::optional(std::move(text));
}

///^[0-9-]{10,17}$/
bool looks_like_isbn(std::string_view text) {
	return text.size() >= 10 && text.size() <= 17 && std::ranges::all_of(text, [](char c) { return (c >= '0' && c <= '9') || c == '-'; });
}

//<dc:identifier> は、属性の種類で ISBN と全国書誌番号などを分けている
std::optional<std::string> isbn_of(const Node& item) {
	for (const Node& identifier : item.all("identifier")) {
		const std::string* type = identifier.attribute("type");
		if (!(type && portus::to_lower(*type).find("isbn") != std::string::npos) && !looks_like_isbn(identifier.text())) continue;
		if (std::optional<std::string> isbn = normalize_isbn13(identifier.text())) return isbn;
	}
	return std::nullopt;
}

std::optional<Candidate> candidate_of(const Node& item) {
	const std::string title = text_of(item, "title");
	if (title.empty()) return std::nullopt;
	const std::string volume = text_of(item, "volume");
	const std::optional<std::string> issued = non_empty(text_of(item, "issued"));
	std::vector<std::string> creators;
	for (const Node& creator : item.all("creator")) creators.push_back(creator.text());
	Candidate book;
	book.isbn13 = isbn_of(item);
	book.title = volume.empty() ? title : title + " " + volume;
	book.authors = clean_authors(creators);
	book.publisher = non_empty(text_of(item, "publisher"));
	book.series = non_empty(text_of(item, "seriesTitle"));
	book.published_on = normalize_date(issued ? *issued : text_of(item, "date"));
	book.url = non_empty(text_of(item, "link"));
	book.source = "ndl";
	return book;
}

}

std::vector<Candidate> read_ndl_answer(std::string_view text) {
	const Node root = xml::parse_loose(text, xml::Cdata::as_text);
	const Node* const rss = root.only("rss");
	const Node* const channel = rss ? rss->only("channel") : nullptr;
	if (!channel) return {};
	std::vector<Candidate> books;
	for (const Node& item : channel->all("item")) {
		if (std::optional<Candidate> book = candidate_of(item)) books.push_back(std::move(*book));
	}
	return books;
}

std::vector<Candidate> search_ndl(const Access& access, const NdlQuery& query) {
	if (query.creator.empty() && query.title.empty()) return {};
	lapilli::url::QueryList fields;
	if (!query.creator.empty()) fields.emplace_back("creator", query.creator);
	if (!query.title.empty()) fields.emplace_back("title", query.title);
	if (!query.from.empty()) fields.emplace_back("from", query.from);
	fields.emplace_back("cnt", std::to_string(query.limit));
	//図書に絞る。昔の API の数の書き方 (1) を送ると、失敗にならずに 0 件が返る
	fields.emplace_back("mediatype", "books");
	const std::string base = net::service_base(access.env, "MEMORIA_NDL_SEARCH_BASE", "https://ndlsearch.ndl.go.jp");
	return read_ndl_answer(fetch_xml(access, base + "/api/opensearch?" + lapilli::url::serialize_query(fields)));
}

}
