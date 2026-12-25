// Domain: shopping-search
#include "shopping/crawl.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <utility>

#include <lapilli/url.hpp>
#include <portus/util.hpp>

#include "chains/side_by_side.hpp"
#include "charset/decode.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"
#include "net/declared_charset.hpp"
#include "net/fetch_error.hpp"
#include "net/public_fetch.hpp"
#include "net/web_url.hpp"
#include "shopping/page_offers.hpp"

namespace memoria::server::shopping {

using portus::Json;

namespace {

constexpr std::size_t kMaxConcurrent = 4;
constexpr std::size_t kMaxFailureUnits = 240;
constexpr std::size_t kMaxShownBytes = 200 * 1024;		//結果 1 つの上限 (256 KiB) に、ほかの項目の分を残す
constexpr const char* kUserAgent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/124 Safari/537.36 MemoriaShoppingCrawler/1.0";

std::string page_address(const Source& source, const std::optional<std::string>& query) {
	if (!query || !source.search_url) return source.page_url;
	constexpr std::string_view kPlace = "{query}";
	const std::string word = lapilli::url::encode_uri_component(*query);
	std::string url = *source.search_url;
	for (std::size_t at = url.find(kPlace); at != std::string::npos; at = url.find(kPlace, at + word.size())) url.replace(at, kPlace.size(), word);
	return url;
}

bool is_html(const std::string& content_type) {
	const std::string lower = portus::to_lower(content_type);
	return lower.empty() || lower.find("text/html") != std::string::npos || lower.find("application/xhtml") != std::string::npos;
}

struct Page {
	std::string html;
	std::string url;
};

Page fetch_page(const std::string& url, const runtime::StopFlag& stop, const net::PublicNetwork& network) {
	if (!net::parse_web_url(url)) throw std::runtime_error("invalid url: " + url);
	net::PublicFetchOptions options;
	options.user_agent = kUserAgent;
	options.accept = "text/html,application/xhtml+xml;q=0.9,*/*;q=0.5";
	options.cancel = stop;
	options.wants_body = [](const portus::Headers& headers) { return is_html(headers.get("content-type")); };
	const net::PublicResponse response = net::fetch_public(url, options, network);
	//状態の文は受け取らないので、番号の後ろは空く (Node 版と同じ文面)
	if (response.status < 200 || response.status >= 300) throw std::runtime_error("HTTP " + std::to_string(response.status) + " ");
	const std::string content_type = response.headers.get("content-type");
	if (!is_html(content_type)) throw std::runtime_error("unsupported content-type: " + content_type);
	const std::string charset = net::declared_charset(content_type, response.body);
	std::optional<std::string> html = charset::decode(response.body, charset);
	if (!html) throw std::runtime_error("unsupported charset: " + charset);
	return { std::move(*html), response.final_url };
}

//画面に出す失敗の文。番地は伏せる
std::string failure_message(std::string_view reason) {
	constexpr std::string_view kTooLarge = "response too large";
	std::string text(reason);
	if (text.starts_with(kTooLarge)) text.replace(0, kTooLarge.size(), "page too large");
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const std::string_view rest = std::string_view(text).substr(at);
		const std::size_t scheme = rest.starts_with("https://") ? 8 : rest.starts_with("http://") ? 7 : 0;
		if (scheme == 0 || scheme == rest.size() || js::whitespace_at(text, at + scheme) != 0) {
			out += text[at++];
			continue;
		}
		out += "[source URL]";
		while (at < text.size() && js::whitespace_at(text, at) == 0) ++at;
	}
	return js::slice_units(out, kMaxFailureUnits);
}

struct Outcome {
	std::vector<Offer> offers;
	std::optional<std::string> failure;
};

}

std::vector<Offer> crawl_source(const Source& source, const std::optional<std::string>& query, const runtime::StopFlag& stop, const net::PublicNetwork& network) {
	try {
		const Page page = fetch_page(page_address(source, query), stop, network);
		return read_offers(page.html, source, { page.url, portus::iso_time(portus::now_ms()) }, query);
	} catch (const net::LookupError&) {
		if (runtime::is_stopped(stop)) throw runtime::Stopped{};
		throw std::runtime_error("dns lookup failed: " + net::host_name_of(page_address(source, query)));
	} catch (const std::exception&) {
		if (runtime::is_stopped(stop)) throw runtime::Stopped{};
		throw;
	}
}

bool is_cheaper(const Offer& left, const Offer& right) {
	const std::optional<double> left_total = left.total_yen();
	const std::optional<double> right_total = right.total_yen();
	if (left_total.has_value() != right_total.has_value()) return left_total.has_value();
	return left_total ? *left_total < *right_total : left.price_yen < right.price_yen;
}

Json fitting(const Json& offers) {
	Json out = Json::array();
	std::size_t bytes = 0;
	for (const Json& offer : offers.items()) {
		bytes += offer.dump().size() + 1;
		if (bytes > kMaxShownBytes) break;
		out.push_back(offer);
	}
	return out;
}

Crawled crawl_sources(const std::vector<Source>& sources, std::size_t max_per_source, const std::optional<std::string>& query, chains::Step& step, const net::PublicNetwork& network) {
	const auto part_of = [](const Source& source) { return chains::Part{ .name = "shop", .key = source.id, .is_required = false, .failure = "shop-unreachable" }; };
	for (const Source& source : sources) step.plan(part_of(source));
	std::vector<Outcome> outcomes(sources.size());
	chains::side_by_side(sources.size(), kMaxConcurrent, [&](std::size_t i) {
		const std::optional<std::string> problem = step.attempt(part_of(sources[i]), [&](chains::Step& unit) {
			std::vector<Offer> offers = crawl_source(sources[i], query, unit.stop(), network);
			if (query) std::ranges::stable_sort(offers, is_cheaper);
			if (offers.size() > max_per_source) offers.erase(offers.begin() + static_cast<std::ptrdiff_t>(max_per_source), offers.end());
			if (!query && offers.empty()) throw chains::Failure("no-offers", false, "商品を抽出できませんでした");
			unit.result(Json::object({ { "count", offers.size() }, { "offers", fitting(to_json(offers)) } }));
			outcomes[i].offers = std::move(offers);
		});
		if (problem) outcomes[i].failure = failure_message(*problem);
	});

	Crawled out{ {}, Json::array() };
	for (std::size_t i = 0; i < sources.size(); ++i) {
		Outcome& outcome = outcomes[i];
		if (outcome.failure) out.failures.push_back(Json::object({ { "sourceId", sources[i].id }, { "sourceName", sources[i].name }, { "message", *outcome.failure } }));
		out.offers.insert(out.offers.end(), std::make_move_iterator(outcome.offers.begin()), std::make_move_iterator(outcome.offers.end()));
	}
	return out;
}

}
