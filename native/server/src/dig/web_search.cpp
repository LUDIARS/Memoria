#include "dig/web_search.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <exception>
#include <optional>

#include <lapilli/url.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "html/document.hpp"
#include "js/text.hpp"
#include "net/public_fetch.hpp"
#include "net/web_url.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::dig {

using html::Document;
using portus::Json;
using std::chrono::milliseconds;

namespace {

constexpr milliseconds kTimeout{ 12'000 };		//2 つのエンジンを合わせて
constexpr std::size_t kMaxResults = 10;
constexpr std::size_t kMaxSnippetUnits = 600;
constexpr const char* kUserAgent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/132.0 Safari/537.36";

struct Engine {
	const char* name;
	std::string url;
	Json (*read)(std::string_view html);
};

std::string text_in(const Document& page, Document::NodeId element) {
	return element == Document::kNone ? "" : std::string(portus::ecma_trim(page.text(element)));
}

bool is_web_address(std::string_view url) {
	return url.starts_with("https://") || url.starts_with("http://");
}

//結果 1 つを足す。題名が無いもの、行き先が Web でないもの (広告の飛び先など) は載せない
void add_result(Json& results, const std::string& title, const std::string& url, const std::string& snippet) {
	if (results.items().size() >= kMaxResults || title.empty() || !is_web_address(url)) return;
	results.push_back(Json::object({
		{ "title", title }, { "url", url }, { "snippet", js::slice_units(snippet, kMaxSnippetUnits) }, { "domain", net::host_name_of(url) },
	}));
}

//DuckDuckGo の結果は、本当の行き先を包んだ「/l/?uddg=…」になっている
std::string unwrapped(const std::string& href) {
	static const net::WebUrl base = net::parse_web_url("https://duckduckgo.com").value();
	const std::optional<net::WebUrl> url = net::resolve_web_url(href, base);
	if (!url) return href;
	const std::optional<std::string> target = lapilli::url::query_get(lapilli::url::parse_query(url->search), "uddg");
	if (url->pathname != "/l/" || !target) return url->href();
	return lapilli::url::decode_uri_component(*target).value_or(href);
}

std::string fetch_html(const std::string& url, milliseconds timeout, const net::CancelFlag& cancel, const net::PublicNetwork& network) {
	net::PublicFetchOptions options;
	options.timeout = timeout;
	options.is_cut = true;
	options.user_agent = kUserAgent;
	options.accept = "text/html";
	options.accept_language = "ja,en;q=0.7";
	options.cancel = cancel;
	return portus::utf8_decode_lossy(net::fetch_public(url, options, network).body);
}

}

SearchSites search_sites(const EnvLookup& env) {
	return {
		.duckduckgo = env("MEMORIA_DUCKDUCKGO_BASE").value_or("https://html.duckduckgo.com"),
		.bing = env("MEMORIA_BING_BASE").value_or("https://www.bing.com"),
	};
}

Json read_duckduckgo(std::string_view html) {
	const Document page = Document::parse(html);
	Json results = Json::array();
	for (const Document::NodeId result : page.find_all([&](Document::NodeId id) { return page.has_class(id, "result"); })) {
		const Document::NodeId link = page.find_in(result, [&](Document::NodeId id) {
			return page.is_named(id, "a") && (page.has_class(id, "result__a") || page.is_inside(id, [&](Document::NodeId outer) { return page.has_class(outer, "result__title"); }));
		});
		if (link == Document::kNone) continue;
		const Document::NodeId snippet = page.find_in(result, [&](Document::NodeId id) { return page.has_class(id, "result__snippet"); });
		add_result(results, text_in(page, link), unwrapped(page.attribute(link, "href").value_or("")), text_in(page, snippet));
	}
	return results;
}

Json read_bing(std::string_view html) {
	const Document page = Document::parse(html);
	const auto is_within = [&](Document::NodeId id, std::string_view class_name) {
		return page.is_inside(id, [&](Document::NodeId outer) { return page.has_class(outer, class_name); });
	};
	Json results = Json::array();
	for (const Document::NodeId item : page.find_all([&](Document::NodeId id) {
		return page.is_named(id, "li") && page.has_class(id, "b_algo") && page.attribute(page.parent_of(id), "id") == "b_results";
	})) {
		const Document::NodeId link = page.find_in(item, [&](Document::NodeId id) {
			return page.is_named(id, "a") && page.is_inside(id, [&](Document::NodeId outer) { return page.is_named(outer, "h2"); });
		});
		if (link == Document::kNone) continue;
		const Document::NodeId snippet = page.find_in(item, [&](Document::NodeId id) {
			return ((page.is_named(id, "p") || page.has_class(id, "b_lineclamp4")) && is_within(id, "b_caption")) || (page.is_named(id, "li") && is_within(id, "b_dList"));
		});
		add_result(results, text_in(page, link), page.attribute(link, "href").value_or(""), text_in(page, snippet));
	}
	return results;
}

Json search_web(const std::string& query, std::string_view preferred, const SearchSites& sites, const net::CancelFlag& cancel, const net::PublicNetwork& network) {
	if (query.empty()) return Json();
	const std::string words = portus::percent_encode_component(query);
	std::array<Engine, 2> engines = { {
		{ "duckduckgo", sites.duckduckgo + "/html/?q=" + words, read_duckduckgo },
		{ "bing", sites.bing + "/search?q=" + words + "&form=QBLH", read_bing },
	} };
	if (preferred == "bing") std::swap(engines[0], engines[1]);

	const auto deadline = std::chrono::steady_clock::now() + kTimeout;
	for (const Engine& engine : engines) {
		const auto left = std::chrono::duration_cast<milliseconds>(deadline - std::chrono::steady_clock::now());
		if (left <= milliseconds::zero()) break;
		try {
			Json results = engine.read(fetch_html(engine.url, left, cancel, network));
			if (!results.items().empty()) return Json::object({ { "engine", engine.name }, { "results", std::move(results) }, { "fetched_at", portus::iso_time(portus::now_ms()) } });
		} catch (const std::exception&) {
			if (runtime::is_stopped(cancel)) throw runtime::Stopped{};
			//もう片方のエンジンを試す
		}
	}
	return Json();
}

}
