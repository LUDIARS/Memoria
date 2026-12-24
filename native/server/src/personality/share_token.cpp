// Domain: personality-export
#include "personality/share_token.hpp"

#include <cstddef>
#include <optional>

#include <portus/crypto.hpp>

#include "js/date_parse.hpp"
#include "settings/store.hpp"

namespace memoria::server::personality {

using portus::Json;

namespace {

constexpr const char* kHashKey = "personality_share.token_hash";
constexpr const char* kIssuedAtKey = "personality_share.issued_at";
constexpr const char* kExpiresAtKey = "personality_share.expires_at";
constexpr std::int64_t kLifetimeMs = 30LL * 24 * 60 * 60 * 1000;
constexpr std::size_t kTokenBytes = 32;

std::string hash_of(const std::string& token) {
	return portus::hex(portus::sha256(token));
}

Json text_or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

}

Json issue_token(db::Database& db, std::int64_t now_ms) {
	const std::string token = portus::base64url_encode(portus::random_bytes(kTokenBytes));
	const std::string issued_at = js::iso_string(static_cast<double>(now_ms));
	const std::string expires_at = js::iso_string(static_cast<double>(now_ms + kLifetimeMs));
	settings::save(db, { { kHashKey, hash_of(token) }, { kIssuedAtKey, issued_at }, { kExpiresAtKey, expires_at } });
	return Json::object({ { "token", token }, { "issuedAt", issued_at }, { "expiresAt", expires_at } });
}

void revoke_token(db::Database& db) {
	settings::save(db, { { kHashKey, std::nullopt }, { kIssuedAtKey, std::nullopt }, { kExpiresAtKey, std::nullopt } });
}

Json token_status(db::Database& db) {
	const settings::Values values = settings::load(db);
	return Json::object({ { "hasToken", !values.text(kHashKey).empty() }, { "issuedAt", text_or_null(values.find(kIssuedAtKey)) }, { "expiresAt", text_or_null(values.find(kExpiresAtKey)) } });
}

bool is_valid_token(db::Database& db, const std::string& presented, std::int64_t now_ms) {
	const settings::Values values = settings::load(db);
	const std::string hash = values.text(kHashKey);
	const std::optional<std::int64_t> expires_at = js::parse_date(values.text(kExpiresAtKey));
	if (presented.empty() || hash.empty() || !expires_at || now_ms >= *expires_at) return false;
	return portus::constant_time_equal(hash, hash_of(presented));
}

}
