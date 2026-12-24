// Domain: public-web-access
#include "net/browser_page.hpp"

#include <algorithm>
#include <exception>
#include <iterator>
#include <utility>

#include <portus/util.hpp>

#include "charset/decode.hpp"
#include "js/utf8.hpp"
#include "net/declared_charset.hpp"
#include "net/public_fetch.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::net {

namespace {

constexpr const char* kUserAgent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36 Memoria/0.2";
constexpr const char* kAccept = "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8";
constexpr const char* kAcceptLanguage = "ja,en;q=0.9";
constexpr std::string_view kOwnHosts[] = { "localhost", "127.0.0.1", "0.0.0.0", "::1", "[::1]" };

//見出しの値はバイト列なので、1 バイトを 1 文字として読む (fetch と同じ)
std::string header_text(const portus::Headers& headers, std::string_view lower_name) {
	std::string out;
	for (const char byte : headers.combined(lower_name).value_or("")) js::append_utf8(out, static_cast<unsigned char>(byte));
	return out;
}

bool says_html(const portus::Headers& headers) {
	const std::string type = portus::to_lower(header_text(headers, "content-type"));
	return type.find("text/html") != std::string::npos || type.find("application/xhtml") != std::string::npos;
}

//持っていない文字コードでも、題名の英数字は読めるので UTF-8 として続ける
std::string decode_html(const std::string& bytes, const std::string& content_type) {
	if (std::optional<std::string> text = charset::decode(bytes, declared_charset(content_type, bytes))) return std::move(*text);
	return charset::decode(bytes, "utf-8").value_or("");
}

}

std::string BrowserPage::header(std::string_view lower_name) const {
	return header_text(headers, lower_name);
}

bool is_own_host(std::string_view host) {
	return host.empty() || std::ranges::find(kOwnHosts, portus::to_lower(host)) != std::end(kOwnHosts);
}

BrowserPage fetch_browser_page(const std::string& url, std::chrono::milliseconds timeout, const CancelFlag& cancel, const PublicNetwork& network) {
	PublicFetchOptions options;
	options.timeout = timeout;
	options.is_cut = true;
	options.wants_body = says_html;
	options.accept = kAccept;
	options.accept_language = kAcceptLanguage;
	options.user_agent = kUserAgent;
	options.cancel = cancel;
	try {
		PublicResponse response = fetch_public(url, options, network);
		BrowserPage page;
		page.status = response.status;
		page.content_type = header_text(response.headers, "content-type");
		page.is_html = says_html(response.headers);
		if (page.is_ok() && page.is_html) page.html = decode_html(response.body, page.content_type);
		page.headers = std::move(response.headers);
		return page;
	} catch (const std::exception&) {
		if (runtime::is_stopped(cancel)) throw runtime::Stopped{};
		throw;
	}
}

}
