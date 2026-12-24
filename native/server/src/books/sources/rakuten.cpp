// Domain: books
#include "books/sources/rakuten.hpp"

#include <cmath>
#include <utility>

#include <lapilli/url.hpp>

#include "books/names.hpp"
#include "js/coerce.hpp"
#include "net/known_service.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

std::optional<std::string> non_empty(const Json& value) {
	return value.as_string().empty() ? std::nullopt : std::optional(value.as_string());
}

std::optional<Candidate> candidate_of(const Json& item) {
	const std::string& title = item.at("title").as_string();
	const std::string& subtitle = item.at("subTitle").as_string();
	if (title.empty()) return std::nullopt;
	const double average = js::to_number(item.find("reviewAverage"));		//文字列で届く
	Candidate book;
	book.isbn13 = normalize_isbn13(item.at("isbn").as_string());
	book.title = subtitle.empty() ? title : title + " " + subtitle;
	book.authors = clean_authors(split_any(item.at("author").as_string(), U"/／,，"));
	book.publisher = non_empty(item.at("publisherName"));
	book.series = non_empty(item.at("seriesName"));
	book.published_on = normalize_date(item.at("salesDate").as_string());
	book.cover_url = non_empty(item.at("largeImageUrl"));
	if (!book.cover_url) book.cover_url = non_empty(item.at("mediumImageUrl"));
	book.url = non_empty(item.at("itemUrl"));
	book.source = "rakuten";
	if (std::isfinite(average) && average > 0) book.rating = average;
	if (item.at("reviewCount").is_number()) book.rating_count = item.at("reviewCount").as_number();
	return book;
}

}

std::vector<Candidate> search_rakuten(const Access& access, const RakutenQuery& query) {
	const bool is_ranked = query.order == RakutenQuery::Order::best_selling;
	lapilli::url::QueryList fields = { { "format", "json" }, { "applicationId", query.application_id }, { "hits", std::to_string(query.limit) }, { "sort", is_ranked ? "sales" : "-releaseDate" } };
	for (const auto& [name, value] : { std::pair("author", &query.author), std::pair("title", &query.title), std::pair("keyword", &query.keyword) }) {
		if (!value->empty()) fields.emplace_back(name, *value);
	}
	const std::string base = net::service_base(access.env, "MEMORIA_RAKUTEN_BOOKS_BASE", "https://app.rakuten.co.jp");
	const Json answer = fetch_json(access, base + "/services/api/BooksBook/Search/20170404?" + lapilli::url::serialize_query(fields));
	std::vector<Candidate> books;
	const Json::Array& items = answer.at("Items").items();
	for (std::size_t i = 0; i < items.size(); ++i) {
		std::optional<Candidate> book = candidate_of(items[i].at("Item"));
		if (!book) continue;
		if (is_ranked) book->sales_rank = static_cast<double>(i + 1);		//題名の無いものも、順位は 1 つ使う
		books.push_back(std::move(*book));
	}
	return books;
}

}
