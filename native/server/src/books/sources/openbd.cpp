// Domain: books
#include "books/sources/openbd.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>

#include "books/names.hpp"
#include "net/known_service.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr std::size_t kMaxPerRequest = 50;

std::optional<std::string> non_empty(const Json& value) {
	return value.as_string().empty() ? std::nullopt : std::optional(value.as_string());
}

std::optional<Candidate> candidate_of(const Json& record) {
	const Json& summary = record.at("summary");
	const std::string& isbn = summary.at("isbn").as_string();
	const std::string& title = summary.at("title").as_string();
	const std::string& volume = summary.at("volume").as_string();
	if (isbn.empty() || title.empty()) return std::nullopt;
	Candidate book;
	book.isbn13 = isbn;
	book.title = volume.empty() ? title : title + " " + volume;
	book.authors = clean_authors(split_any(summary.at("author").as_string(), U",，"));
	book.publisher = non_empty(summary.at("publisher"));
	book.series = non_empty(summary.at("series"));
	book.published_on = normalize_date(summary.at("pubdate").as_string());
	book.cover_url = non_empty(summary.at("cover"));
	book.url = "https://www.hanmoto.com/bd/isbn/" + isbn;
	book.source = "openbd";
	return book;
}

std::vector<std::string> without_repeats(const std::vector<std::string>& isbns) {
	std::vector<std::string> out;
	std::set<std::string> seen;
	for (const std::string& isbn : isbns) {
		if (!isbn.empty() && seen.insert(isbn).second) out.push_back(isbn);
	}
	return out;
}

}

std::map<std::string, Candidate> look_up_openbd(const Access& access, const std::vector<std::string>& isbns) {
	const std::string base = net::service_base(access.env, "MEMORIA_OPENBD_BASE", "https://api.openbd.jp") + "/v1/get?isbn=";
	const std::vector<std::string> wanted = without_repeats(isbns);
	std::map<std::string, Candidate> found;
	for (std::size_t at = 0; at < wanted.size(); at += kMaxPerRequest) {
		std::string url = base;
		for (std::size_t i = at; i < std::min(at + kMaxPerRequest, wanted.size()); ++i) url += (i == at ? "" : ",") + wanted[i];
		const Json records = fetch_json(access, url);
		if (!records.is_array()) throw std::runtime_error("records is not iterable");
		for (const Json& record : records.items()) {
			if (std::optional<Candidate> book = candidate_of(record)) found.insert_or_assign(*book->isbn13, *book);
		}
	}
	return found;
}

std::vector<Candidate> with_openbd(const Access& access, std::vector<Candidate> books) {
	std::vector<std::string> isbns;
	for (const Candidate& book : books) {
		if (book.isbn13) isbns.push_back(*book.isbn13);
	}
	if (isbns.empty()) return books;
	const std::map<std::string, Candidate> found = look_up_openbd(access, isbns);
	for (Candidate& book : books) {
		const auto hit = book.isbn13 ? found.find(*book.isbn13) : found.end();
		if (hit == found.end()) continue;
		const Candidate& known = hit->second;
		if (!book.publisher) book.publisher = known.publisher;
		if (!book.series) book.series = known.series;
		if (!book.published_on) book.published_on = known.published_on;
		if (known.cover_url) book.cover_url = known.cover_url;
		if (book.authors.empty()) book.authors = known.authors;
	}
	return books;
}

}
