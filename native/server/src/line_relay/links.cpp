// Domain: line-integration
#include "line_relay/links.hpp"

#include <cstddef>
#include <limits>
#include <optional>

#include <portus/crypto.hpp>
#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::line_relay {

using portus::Json;

namespace {

constexpr std::int64_t kCodeLifeMs = 10 * 60 * 1000;
constexpr std::uint32_t kCodes = 1'000'000;
constexpr std::size_t kCodeDigits = 6;

//0 以上 kCodes 未満を、どれも同じ確からしさで選ぶ
std::uint32_t random_code() {
	constexpr std::uint32_t kFair = std::numeric_limits<std::uint32_t>::max() / kCodes * kCodes;		//これ以上は余りが偏るので引き直す
	for (;;) {
		std::uint32_t value = 0;
		for (const char byte : portus::random_bytes(sizeof value)) value = value << 8 | static_cast<unsigned char>(byte);
		if (value < kFair) return value % kCodes;
	}
}

std::string padded(std::uint32_t code) {
	const std::string digits = std::to_string(code);
	return std::string(kCodeDigits - digits.size(), '0') + digits;
}

}

LinkCode issue_link_code(db::Database& db, std::int64_t now_ms) {
	const LinkCode issued{ padded(random_code()), portus::iso_time(now_ms + kCodeLifeMs) };
	lapilli::sqlite::Transaction tx(db);
	db::execute(db, "DELETE FROM line_relay_link_codes WHERE used_at IS NULL OR code = ?", { issued.code });
	db::execute(db, "INSERT INTO line_relay_link_codes (code, expires_at, used_at, created_at) VALUES (?, ?, NULL, ?)", { issued.code, issued.expires_at, portus::iso_time(now_ms) });
	tx.commit();
	return issued;
}

Redeemed redeem_link_code(db::Database& db, const std::string& talk, const std::string& code, std::int64_t now_ms) {
	lapilli::sqlite::Transaction tx(db);
	const Json row = db::select_one(db, "SELECT expires_at, used_at FROM line_relay_link_codes WHERE code = ?", { code });
	if (row.is_null()) return Redeemed::unknown;
	if (!row.at("used_at").is_null()) return Redeemed::used;
	const std::optional<std::int64_t> expires_at = js::parse_date(row.at("expires_at").as_string());
	if (expires_at && *expires_at <= now_ms) return Redeemed::expired;
	const std::string at = portus::iso_time(now_ms);
	db::execute(db, "UPDATE line_relay_link_codes SET used_at = ? WHERE code = ?", { at, code });
	db::execute(db, "INSERT INTO line_relay_links (talk, linked_at) VALUES (?, ?) ON CONFLICT(talk) DO UPDATE SET linked_at = excluded.linked_at", { talk, at });
	tx.commit();
	return Redeemed::linked;
}

bool is_linked(db::Database& db, const std::string& talk) {
	return !db::select_one(db, "SELECT 1 AS found FROM line_relay_links WHERE talk = ?", { talk }).is_null();
}

bool forget_talk(db::Database& db, const std::string& talk) {
	lapilli::sqlite::Transaction tx(db);
	db::execute(db, "DELETE FROM line_relay_pending WHERE talk = ?", { talk });
	const bool was_linked = db::execute(db, "DELETE FROM line_relay_links WHERE talk = ?", { talk }).changes > 0;
	tx.commit();
	return was_linked;
}

std::int64_t count_linked(db::Database& db) {
	return db.prepare("SELECT COUNT(*) FROM line_relay_links").first([](const auto& row) { return row.column_int64(0); }).value_or(0);
}

}
