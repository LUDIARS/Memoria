// Domain: tendentia-link
#include "tendentia/overview.hpp"

#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/web_url.hpp"

namespace memoria::server::tendentia {

using portus::Json;

namespace {

constexpr std::size_t kMaxCrossHits = 8;
constexpr std::size_t kMaxReasons = 3;
constexpr std::size_t kMaxTextUnits = 300;

std::string short_text(const Json& value) {
	return value.is_string() ? js::slice_units(js::trimmed(value), kMaxTextUnits) : "";
}

Json web_link(const Json& value) {
	const std::optional<net::WebUrl> url = value.is_string() ? net::parse_web_url(value.as_string()) : std::nullopt;
	return url && net::is_http(*url) ? Json(url->href()) : Json();
}

Json highlights_of(const Json& genre) {
	Json out = Json::array();
	for (const Json& one : genre.at("highlights").items()) {
		const std::string title = short_text(one.at("title"));
		if (title.empty()) continue;
		Json reasons = Json::array();
		for (const Json& reason : one.at("reasons").items()) {
			if (reason.is_string() && reasons.items().size() < kMaxReasons) reasons.push_back(reason);
		}
		const double rank = one.at("rank").as_number();
		out.push_back(Json::object({
			{ "title", title }, { "url", web_link(one.at("url")) }, { "sourceName", short_text(one.at("sourceName")) }, { "rank", std::isfinite(rank) ? rank : 0 }, { "reasons", std::move(reasons) },
		}));
	}
	return out;
}

//いくつものサイトで話題のもの
Json cross_hits_of(const Json& overview) {
	Json out = Json::array();
	for (const Json& hit : overview.at("crossHits").items()) {
		const std::string title = short_text(hit.at("title"));
		if (title.empty() || out.items().size() >= kMaxCrossHits) continue;
		Json names = Json::array();
		for (const Json& source : hit.at("sources").items()) {
			if (std::string name = short_text(source.at("name")); !name.empty()) names.push_back(std::move(name));
		}
		out.push_back(Json::object({ { "title", title }, { "sourceNames", std::move(names) } }));
	}
	return out;
}

}

Json summarize_overview(const Json& overview) {
	if (!overview.is_object()) throw std::runtime_error("Tendentia の応答に overview がありません");
	Json genres = Json::array();
	for (const Json& genre : overview.at("genres").items()) {
		const std::string name = short_text(genre.at("genre"));
		Json highlights = highlights_of(genre);
		if (name.empty() || highlights.items().empty()) continue;
		genres.push_back(Json::object({ { "genre", name }, { "label", short_text(genre.at("label")) }, { "highlights", std::move(highlights) } }));
	}
	const Json& last_crawled = overview.at("lastCrawledAt");
	return Json::object({ { "lastCrawledAt", last_crawled.is_string() ? last_crawled : Json() }, { "crossHits", cross_hits_of(overview) }, { "genres", std::move(genres) } });
}

}
