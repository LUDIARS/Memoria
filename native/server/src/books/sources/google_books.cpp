// Domain: books
#include "books/sources/google_books.hpp"

#include <lapilli/url.hpp>
#include <portus/text.hpp>

#include "books/names.hpp"
#include "js/coerce.hpp"
#include "net/known_service.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

std::string words_of(const GoogleQuery& query) {
	std::string out;
	const auto add = [&](const std::string& term) { out += (out.empty() ? "" : " ") + term; };
	if (!query.author.empty()) add("inauthor:\"" + query.author + "\"");
	if (!query.title.empty()) add("intitle:\"" + query.title + "\"");
	if (!query.words.empty()) add(query.words);
	return out;
}

std::vector<std::string> texts_of(const Json& list) {
	std::vector<std::string> out;
	for (const Json& item : list.items()) out.push_back(item.as_string());
	return out;
}

std::optional<std::string> isbn_of(const Json& identifiers) {
	for (const Json& one : identifiers.items()) {
		if (std::optional<std::string> isbn = normalize_isbn13(one.at("identifier").as_string())) return isbn;
	}
	return std::nullopt;
}

//http で返ることがあるので、画面が混ざった中身として止めないように https にそろえる
std::optional<std::string> cover_of(const Json& links) {
	constexpr std::string_view kPlain = "http:";
	std::optional<std::string> cover = js::string_only(links.at("thumbnail"));
	if (!cover) cover = js::string_only(links.at("smallThumbnail"));
	if (cover && cover->starts_with(kPlain)) cover->replace(0, kPlain.size(), "https:");
	return cover;
}

std::optional<double> number_only(const Json& value) {
	return value.is_number() ? std::optional(value.as_number()) : std::nullopt;
}

std::optional<Candidate> candidate_of(const Json& volume) {
	const Json& info = volume.at("volumeInfo");
	const std::string& title = info.at("title").as_string();
	const std::string& subtitle = info.at("subtitle").as_string();
	if (title.empty()) return std::nullopt;
	Candidate book;
	book.isbn13 = isbn_of(info.at("industryIdentifiers"));
	book.title = subtitle.empty() ? title : title + " " + subtitle;
	book.authors = clean_authors(texts_of(info.at("authors")));
	book.publisher = js::string_only(info.at("publisher"));
	book.published_on = normalize_date(info.at("publishedDate").as_string());
	book.cover_url = cover_of(info.at("imageLinks"));
	book.url = js::string_only(info.at("infoLink"));
	book.source = "google_books";
	book.rating = number_only(info.at("averageRating"));
	book.rating_count = number_only(info.at("ratingsCount"));
	return book;
}

}

std::vector<Candidate> search_google_books(const Access& access, const GoogleQuery& query) {
	const std::string words = words_of(query);
	if (portus::ecma_trim(words).empty()) return {};
	//country が無いと、どこの国からか分からずに 403 になることがある
	const std::string url = net::service_base(access.env, "MEMORIA_GOOGLE_BOOKS_BASE", "https://www.googleapis.com") + "/books/v1/volumes?" + lapilli::url::serialize_query({
		{ "q", words }, { "maxResults", std::to_string(query.limit) }, { "orderBy", query.newest_first ? "newest" : "relevance" }, { "printType", "books" }, { "country", "JP" },
	});
	const Json answer = fetch_json(access, url);
	std::vector<Candidate> books;
	for (const Json& volume : answer.at("items").items()) {
		if (std::optional<Candidate> book = candidate_of(volume)) books.push_back(std::move(*book));
	}
	return books;
}

}
