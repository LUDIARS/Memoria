// Domain: http-api
#include "settings/ingest_key.hpp"

#include <portus/crypto.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"

namespace memoria::server::settings {

namespace {

constexpr std::size_t kShownChars = 4;

std::string trimmed(std::string_view text) {
	return std::string(portus::ecma_trim(text));
}

//"Basic base64(user:pass)" の pass。形が違えば nullopt
std::optional<std::string> basic_password(std::string_view authorization) {
	constexpr std::string_view kPrefix = "Basic ";
	if (!portus::starts_with(authorization, kPrefix)) return std::nullopt;
	const std::string decoded = portus::base64_decode_lenient(portus::ecma_trim(authorization.substr(kPrefix.size())));
	const std::size_t colon = decoded.find(':');
	if (colon == std::string::npos) return std::nullopt;
	return decoded.substr(colon + 1);
}

std::optional<std::string> bearer_token(std::string_view authorization) {
	constexpr std::string_view kPrefix = "Bearer ";
	if (!portus::starts_with(authorization, kPrefix)) return std::nullopt;
	return trimmed(authorization.substr(kPrefix.size()));
}

}

IngestKey ingest_key(const Values& values, const EnvLookup& env) {
	if (std::string stored = trimmed(values.text("locations.ingest_key")); !stored.empty()) return { std::move(stored), "settings" };
	const std::string from_env = env("LOCATIONS_INGEST_KEY").value_or("");
	return { trimmed(from_env), from_env.empty() ? "none" : "env" };
}

std::optional<portus::Reply> reject_ingest(const std::string& key, const portus::Headers& headers) {
	if (key.empty()) return std::nullopt;
	const std::string authorization = headers.get("authorization");
	const std::optional<std::string> offered[] = { headers.combined("x-memoria-ingest-key"), bearer_token(authorization), basic_password(authorization) };
	for (const auto& candidate : offered) {
		if (candidate && portus::constant_time_equal(*candidate, key)) return std::nullopt;
	}
	portus::Reply reply = http::error_reply("invalid ingest key", 401);
	http::set_header(reply, "www-authenticate", "Basic realm=\"memoria-locations\"");
	return reply;
}

std::string mask_key(std::string_view key) {
	if (key.size() <= kShownChars * 2) return std::string(key.size(), '*');
	return std::string(key.substr(0, kShownChars)) + "…" + std::string(key.substr(key.size() - kShownChars));
}

}
