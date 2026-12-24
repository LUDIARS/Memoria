// Domain: line-integration
#include "line_relay/token.hpp"

#include <cstddef>
#include <string_view>

#include <portus/crypto.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/utf8.hpp"
#include "settings/store.hpp"

namespace memoria::server::line_relay {

namespace {

constexpr const char* kHashKey = "features.line_relay.token_hash";
constexpr std::size_t kTokenBytes = 32;

std::string hash_of(std::string_view token) {
	return portus::hex(portus::sha256(token));
}

std::string stored_hash(db::Database& db) {
	return std::string(portus::ecma_trim(settings::load(db).text(kHashKey)));
}

//正規表現の /^Bearer\s+(\S+)$/i
std::optional<std::string_view> bearer_token(std::string_view header) {
	constexpr std::string_view kScheme = "bearer";
	if (portus::to_lower(header.substr(0, kScheme.size())) != kScheme) return std::nullopt;
	const std::string_view after = header.substr(kScheme.size());
	std::size_t begin = 0;
	while (const std::size_t space = js::whitespace_at(after, begin)) begin += space;
	const std::string_view token = after.substr(begin);
	if (begin == 0 || token.empty()) return std::nullopt;
	for (std::size_t at = 0; at < token.size(); ++at) {
		if (js::whitespace_at(token, at) > 0) return std::nullopt;
	}
	return token;
}

}

bool is_token_issued(db::Database& db) {
	return !stored_hash(db).empty();
}

std::string issue_token(db::Database& db) {
	std::string token = portus::base64url_encode(portus::random_bytes(kTokenBytes));
	settings::save(db, { { kHashKey, hash_of(token) } });
	return token;
}

void clear_token(db::Database& db) {
	settings::save(db, { { kHashKey, std::nullopt } });
}

TokenCheck check_token(db::Database& db, const std::optional<std::string>& authorization) {
	const std::string stored = stored_hash(db);
	if (stored.empty()) return TokenCheck::not_configured;
	const std::optional<std::string_view> token = authorization ? bearer_token(*authorization) : std::nullopt;
	return token && portus::constant_time_equal(stored, hash_of(*token)) ? TokenCheck::ok : TokenCheck::rejected;
}

}
