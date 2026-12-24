// Domain: feed-ingestion
#include "rss/fetch_feed.hpp"

#include <cstddef>
#include <optional>
#include <utility>

#include <portus/text.hpp>

#include "net/fetch_error.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::rss {

namespace {

constexpr std::size_t kMaxBytes = 5 * 1024 * 1024;
constexpr int kMaxRedirects = 5;

net::HopResponse visit(const net::WebUrl& url, const net::Patience& patience, const net::PublicNetwork& network) {
	static const portus::HeaderList headers = {
		{ "User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) Memoria-RSS/0.1" },
		{ "Accept", "application/rss+xml, application/atom+xml, application/xml, text/xml, */*;q=0.5" },
		{ "Accept-Language", "ja,en;q=0.9" },
	};
	net::BodyLimit limit = kMaxBytes + 1;		//1 バイト余分に読んで、超えたかを見分ける
	limit.is_cut = true;
	try {
		net::HopResponse response = net::fetch_public_hop(url, headers, limit, patience, network);
		if (response.body.size() > kMaxBytes) throw net::FetchError("feed too large (over " + std::to_string(kMaxBytes) + " bytes)");
		return response;
	} catch (const net::LookupError&) {
		throw net::BlockedUrlError("dns lookup failed: " + url.hostname);
	}
}

std::string follow(const std::string& start, const net::Patience& patience, const net::PublicNetwork& network) {
	std::optional<net::WebUrl> url = net::parse_web_url(start);
	if (!url) throw net::BlockedUrlError("invalid url: " + start);
	for (int hop = 0;; ++hop) {
		const net::HopResponse response = visit(*url, patience, network);
		const std::string status = "HTTP " + std::to_string(response.status) + " ";
		if (response.status >= 300 && response.status < 400) {
			const std::string location = response.headers.get("location");
			if (location.empty()) throw net::FetchError(status + "without Location");
			if (hop >= kMaxRedirects) throw net::FetchError("too many redirects");
			url = net::resolve_web_url(location, *url);
			if (!url) throw net::FetchError("Invalid URL");
			continue;
		}
		if (response.status < 200 || response.status >= 300) throw net::FetchError(status);		//状態の文は受け取らない
		return portus::utf8_decode_lossy(response.body);
	}
}

}

std::string fetch_feed(const std::string& url, std::chrono::milliseconds timeout, const net::CancelFlag& cancel, const net::PublicNetwork& network) {
	try {
		return follow(url, net::Patience(timeout, cancel), network);
	} catch (const net::FetchError&) {
		if (runtime::is_stopped(cancel)) throw runtime::Stopped{};
		throw;
	}
}

bool is_fetchable(net::WebUrl url, const net::HostLookup& lookup) {
	//利用者名つきの URL は登録でき、取りに行くときに断る (Node 版と同じ)
	url.username.clear();
	url.password.clear();
	try {
		(void)net::resolve_public_address(url, lookup);
		return true;
	} catch (const net::BlockedUrlError&) {
		return false;
	} catch (const net::LookupError&) {
		return false;
	}
}

const char* feed_kind(std::string_view url) {
	const std::string host = net::host_name_of(url);
	if (host.find("trends.google") != std::string::npos) return "google_trends";
	return host.find("hatena") != std::string::npos ? "hatena" : "rss";
}

}
