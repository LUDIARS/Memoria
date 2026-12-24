// Domain: tabula-integration
#include "tabula/connection.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

#include <portus/text.hpp>

namespace memoria::server::tabula {

namespace {

constexpr const char* kModeName = "MEMORIA_TABULA_MODE";
constexpr const char* kLocalMode = "local";
constexpr const char* kSharedMode = "shared";

net::WebUrl checked_url(const std::string& raw, bool must_be_local) {
	std::optional<net::WebUrl> url = net::parse_web_url(raw);
	if (!url) throw std::runtime_error("Invalid URL");
	const bool is_loopback = url->hostname == "localhost" || url->hostname == "127.0.0.1" || url->hostname == "[::1]";
	const bool has_extra = !url->username.empty() || !url->password.empty() || !url->search.empty() || !url->hash.empty();
	//外の相手へは、暗号化した通信だけ
	if (!net::is_http(*url) || has_extra || (must_be_local && !is_loopback) || (url->protocol == "http:" && !is_loopback)) throw std::runtime_error("Invalid Tabula endpoint");
	return std::move(*url);
}

std::string mode_of(const EnvLookup& env) {
	return env(kModeName).value_or(kLocalMode);
}

}

bool is_local_mode(const EnvLookup& env) {
	return mode_of(env) == kLocalMode;
}

Connection find_connection(const EnvLookup& env) {
	const std::string mode = mode_of(env);
	if (mode != kLocalMode && mode != kSharedMode) throw std::runtime_error("Invalid MEMORIA_TABULA_MODE");
	const bool is_local = mode == kLocalMode;
	const std::string raw = env(is_local ? "MEMORIA_TABULA_URL" : "TABULA_URL").value_or("");
	if (raw.empty()) throw std::runtime_error(is_local ? "MEMORIA_TABULA_URL is required from the service catalog" : "TABULA_URL is required");
	net::WebUrl base = checked_url(raw, is_local);
	if (!base.pathname.ends_with('/')) base.pathname += '/';
	net::WebUrl browser = is_local ? base : checked_url(env("TABULA_PUBLIC_URL").value_or(""), false);
	return { std::move(base), std::move(browser), is_local };
}

portus::HeaderList request_headers(const Connection& connection, Purpose purpose, const EnvLookup& env) {
	if (connection.is_local) return { { "Origin", connection.base.origin() } };
	const std::string token = env(purpose == Purpose::read ? "TABULA_READ_TOKEN" : "TABULA_IMPORT_TOKEN").value_or("");
	const std::string_view key = portus::ecma_trim(token);
	if (key.empty()) throw std::runtime_error(std::string("Tabula ") + (purpose == Purpose::read ? "read" : "import") + " token is required");
	return { { "Authorization", "Bearer " + std::string(key) } };
}

std::string local_browser_path(const std::string& page) {
	lapilli::url::QueryList place{ { "workspace", "local" } };
	if (!page.empty()) place.emplace_back("page", page);
	return "/tabula/#" + lapilli::url::serialize_query(place);
}

}
