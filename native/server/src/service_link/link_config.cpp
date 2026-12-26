// Domain: service-link
#include "service_link/link_config.hpp"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <string_view>

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::service_link {

namespace {

constexpr const char* kKey = "MEMORIA_SERVICE_LINK_KEY";
constexpr const char* kCernereKeys = "MEMORIA_SERVICE_LINK_CERNERE_KEYS";
constexpr const char* kClientSecret = "MEMORIA_CERNERE_CLIENT_SECRET";
constexpr std::size_t kMaxCernereKeys = 2;
constexpr std::size_t kFingerprintDigits = 64;

bool is_fingerprint(std::string_view text) {
	return text.size() == kFingerprintDigits && std::ranges::all_of(text, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

std::vector<std::string> read_fingerprints(const std::string& text) {
	std::vector<std::string> out;
	for (const std::string& part : portus::split(text, ',')) out.emplace_back(portus::ecma_trim(part));
	if (out.size() > kMaxCernereKeys || !std::ranges::all_of(out, is_fingerprint)) {
		throw std::runtime_error(std::string(kCernereKeys) + " must be one or two SHA-256 fingerprints (64 lowercase hex digits), separated by a comma");
	}
	return out;
}

std::string read_url(const EnvLookup& env, const char* name) {
	std::string url = env(name).value_or("");
	if (!url.empty() && !url.starts_with("wss://")) throw std::runtime_error(std::string(name) + " must be a wss:// URL");
	return url;
}

//1 行にしか書けない所に置いた PEM は、改行を \n と書いてある
std::string with_line_breaks(std::string text) {
	for (std::size_t at = 0; (at = text.find("\\n", at)) != std::string::npos; ++at) text.replace(at, 2, "\n");
	return text;
}

void remove_variable(const char* name) {
#ifdef _WIN32
	(void)_putenv_s(name, "");
#else
	(void)unsetenv(name);
#endif
}

}

std::optional<LinkConfig> read_link_config(const EnvLookup& env) {
	const std::string open = env("MEMORIA_SERVICE_LINK").value_or("0");
	if (open == "0" || open.empty()) return std::nullopt;
	if (open != "1") throw std::runtime_error("MEMORIA_SERVICE_LINK must be 1 or 0");
	const auto required = [&](const char* name) {
		std::string value = env(name).value_or("");
		if (value.empty()) throw std::runtime_error(std::string("MEMORIA_SERVICE_LINK=1 requires ") + name);
		return value;
	};
	return LinkConfig{
		.private_key_pem = with_line_breaks(required(kKey)),
		.cernere_keys = read_fingerprints(required(kCernereKeys)),
		.cernere_url = read_url(env, "MEMORIA_SERVICE_LINK_CERNERE_URL"),
		.client_id = required("MEMORIA_CERNERE_CLIENT_ID"),
		.client_secret = required(kClientSecret),
		.concordia_url = read_url(env, "MEMORIA_SERVICE_LINK_CONCORDIA_URL"),
	};
}

void forget_link_secrets() {
	remove_variable(kKey);
	remove_variable(kClientSecret);
}

}
