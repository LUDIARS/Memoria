// Domain: books
#include "books/candidate.hpp"

namespace memoria::server::books {

using portus::Json;

Json json_list(const std::vector<std::string>& texts) {
	return Json(Json::Array(texts.begin(), texts.end()));
}

Json to_json(const Candidate& candidate) {
	return Json::object({
		{ "isbn13", json_or_null(candidate.isbn13) }, { "title", candidate.title }, { "authors", json_list(candidate.authors) }, { "publisher", json_or_null(candidate.publisher) },
		{ "series", json_or_null(candidate.series) }, { "publishedOn", json_or_null(candidate.published_on) }, { "coverUrl", json_or_null(candidate.cover_url) },
		{ "url", json_or_null(candidate.url) }, { "source", candidate.source }, { "rating", json_or_null(candidate.rating) }, { "ratingCount", json_or_null(candidate.rating_count) },
		{ "salesRank", json_or_null(candidate.sales_rank) },
	});
}

}
