// Domain: books
#include "books/sources/access.hpp"

#include "net/public_fetch.hpp"

namespace memoria::server::books {

namespace {

constexpr std::size_t kMaxAnswerBytes = 2 * 1024 * 1024;
constexpr const char* kUserAgent = "Memoria-Books/1.0 (personal bookshelf)";

std::string fetch_text(const Access& access, const std::string& url, const char* accept) {
	net::PublicFetchOptions options;
	options.accept = accept;
	options.user_agent = kUserAgent;
	options.max_bytes = kMaxAnswerBytes;
	options.cancel = access.stop;
	try {
		return net::fetch_public_text(url, options).text;
	} catch (const std::exception&) {
		if (runtime::is_stopped(access.stop)) throw runtime::Stopped{};
		throw;
	}
}

}

portus::Json fetch_json(const Access& access, const std::string& url) {
	return portus::Json::parse(fetch_text(access, url, "application/json"));
}

std::string fetch_xml(const Access& access, const std::string& url) {
	return fetch_text(access, url, "application/xml, text/xml, application/rss+xml");
}

}
