// Domain: line-integration
#include "line_relay/pending.hpp"

#include <cstddef>

#include <portus/crypto.hpp>
#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::line_relay {

using portus::Json;

namespace {

constexpr std::int64_t kLifeMs = 30 * 60 * 1000;
constexpr std::size_t kIdBytes = 12;

}

std::string add_pending(db::Database& db, const std::string& talk, PendingAction action, const std::string& text, std::int64_t now_ms) {
	const std::string id = portus::base64url_encode(portus::random_bytes(kIdBytes));
	lapilli::sqlite::Transaction tx(db);
	db::execute(db, "DELETE FROM line_relay_pending WHERE expires_at <= ?", { portus::iso_time(now_ms) });
	db::execute(db, "INSERT INTO line_relay_pending (id, talk, action, text, expires_at) VALUES (?, ?, ?, ?, ?)",
		{ id, talk, action == PendingAction::task ? "task" : "diary", text, portus::iso_time(now_ms + kLifeMs) });
	tx.commit();
	return id;
}

std::optional<Pending> find_pending(db::Database& db, const std::string& talk, const std::string& id, std::int64_t now_ms) {
	const Json row = db::select_one(db, "SELECT action, text, expires_at FROM line_relay_pending WHERE id = ? AND talk = ?", { id, talk });
	if (row.is_null()) return std::nullopt;
	const std::optional<std::int64_t> expires_at = js::parse_date(row.at("expires_at").as_string());
	if (expires_at && *expires_at <= now_ms) return std::nullopt;
	return Pending{ id, row.at("action").as_string() == "task" ? PendingAction::task : PendingAction::diary, row.at("text").as_string() };
}

void remove_pending(db::Database& db, const std::string& id) {
	db::execute(db, "DELETE FROM line_relay_pending WHERE id = ?", { id });
}

std::optional<Pending> take_pending(db::Database& db, const std::string& talk, const std::string& id, std::int64_t now_ms) {
	lapilli::sqlite::Transaction tx(db);
	std::optional<Pending> found = find_pending(db, talk, id, now_ms);
	db::execute(db, "DELETE FROM line_relay_pending WHERE id = ? AND talk = ?", { id, talk });
	tx.commit();
	return found;
}

}
