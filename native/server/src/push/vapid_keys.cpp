// Domain: service-runtime
#include "push/vapid_keys.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>

#include <lapilli/fs.hpp>
#include <portus/crypto.hpp>
#include <portus/json.hpp>

namespace memoria::server::push {

namespace {

constexpr std::size_t kMaxFileBytes = 64 * 1024;
constexpr std::size_t kPublicKeyBytes = 65;
constexpr std::size_t kPrivateKeyBytes = 32;
constexpr const char* kDefaultSubject = "mailto:noreply@memoria.local";

bool is_base64url(std::string_view text) {
	return std::ranges::all_of(text, [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; });
}

void require_key(const std::string& text, std::size_t bytes, const char* name) {
	if (!is_base64url(text) || portus::base64_decode_lenient(text).size() != bytes) {
		throw std::invalid_argument(std::string("VAPID ") + name + " key must be " + std::to_string(bytes) + " bytes in URL safe Base 64");
	}
}

void require_subject(const std::string& subject) {
	if (!subject.starts_with("mailto:") && !subject.starts_with("https:")) throw std::invalid_argument("VAPID_SUBJECT must be an https: or mailto: URL");
}

//ほかの利用者から秘密鍵を読めないようにする。Windows では利用者のフォルダの権限に従う
void hide_from_others(const std::filesystem::path& file, const portus::Logger& log) {
	std::error_code error;
	std::filesystem::permissions(file, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, error);
	if (error) log.warn("[push] could not restrict the VAPID key file: " + error.message());
}

portus::VapidKeys read_file(const std::string& subject, const std::string& bytes) {
	const portus::Json content = portus::Json::parse(bytes);
	return { subject, content.at("publicKey").as_string(), content.at("privateKey").as_string() };
}

portus::VapidKeys create_file(const std::string& subject, const std::filesystem::path& file, const portus::Logger& log) {
	const portus::P256KeyPair pair = portus::p256_generate();
	portus::VapidKeys keys{ subject, portus::base64url_encode(pair.public_key), portus::base64url_encode(pair.private_key) };
	lapilli::fs::write_file_atomic(file, "{\n  \"publicKey\": \"" + keys.public_key + "\",\n  \"privateKey\": \"" + keys.private_key + "\"\n}");
	hide_from_others(file, log);
	log.info("[push] generated VAPID keys at " + lapilli::fs::to_utf8(file));
	return keys;
}

portus::VapidKeys find_keys(const std::filesystem::path& data_dir, const EnvLookup& env, const portus::Logger& log) {
	std::string subject = env("VAPID_SUBJECT").value_or("");
	if (subject.empty()) subject = kDefaultSubject;
	const std::string public_key = env("VAPID_PUBLIC_KEY").value_or("");
	const std::string private_key = env("VAPID_PRIVATE_KEY").value_or("");
	if (!public_key.empty() && !private_key.empty()) return { subject, public_key, private_key };

	const std::filesystem::path file = data_dir / "vapid.json";
	const lapilli::fs::ReadResult found = lapilli::fs::read_file(file, kMaxFileBytes);
	if (found.status == lapilli::fs::ReadStatus::missing) return create_file(subject, file, log);
	if (found.status != lapilli::fs::ReadStatus::ok) throw std::runtime_error("vapid.json cannot be read: " + found.error);
	return read_file(subject, found.bytes);
}

}

portus::VapidKeys load_or_create_vapid_keys(const std::filesystem::path& data_dir, const EnvLookup& env, const portus::Logger& log) {
	portus::VapidKeys keys = find_keys(data_dir, env, log);
	require_subject(keys.subject);
	require_key(keys.public_key, kPublicKeyBytes, "public");
	require_key(keys.private_key, kPrivateKeyBytes, "private");
	return keys;
}

}
