// Domain: service-runtime
#include "push/subscriptions.hpp"

#include <stdexcept>

#include "db/json_row.hpp"

namespace memoria::server::push {

using portus::Json;

namespace {

Json value_or(const Json& value, const Json& fallback) {
	return value.is_null() ? fallback : value;
}

}

Json save_subscription(db::Database& db, const NewSubscription& sub) {
	if (sub.endpoint.as_string().empty() || sub.p256dh.as_string().empty() || sub.auth.as_string().empty()) {
		throw std::invalid_argument("endpoint, p256dh, auth are required");
	}
	const Json existing = db::select_one(db, "SELECT * FROM push_subscriptions WHERE endpoint = ?", { sub.endpoint });
	if (existing.is_null()) {
		return Json(db::execute(db, "INSERT INTO push_subscriptions (endpoint, p256dh, auth, label, user_agent) VALUES (?, ?, ?, ?, ?)",
			{ sub.endpoint, sub.p256dh, sub.auth, sub.label, sub.user_agent }).last_insert_rowid);
	}
	db::execute(db, "UPDATE push_subscriptions SET p256dh = ?, auth = ?, label = ?, user_agent = ?, revoked_at = NULL WHERE id = ?", {
		sub.p256dh, sub.auth, value_or(sub.label, existing.at("label")), value_or(sub.user_agent, existing.at("user_agent")), existing.at("id"),
	});
	return existing.at("id");
}

Json list_subscriptions(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT id, endpoint, label, user_agent, created_at, revoked_at FROM push_subscriptions
		ORDER BY (revoked_at IS NOT NULL), created_at DESC)sql");
}

bool remove_subscription(db::Database& db, double id) {
	return db::execute(db, "DELETE FROM push_subscriptions WHERE id = ?", { id }).changes > 0;
}

std::vector<ActiveSubscription> active_subscriptions(db::Database& db) {
	std::vector<ActiveSubscription> found;
	db.prepare("SELECT id, endpoint, p256dh, auth FROM push_subscriptions WHERE revoked_at IS NULL ORDER BY created_at DESC").for_each([&](const auto& row) {
		found.push_back({ static_cast<double>(row.column_int64(0)), { row.column_text(1), { row.column_text(2), row.column_text(3) } } });
	});
	return found;
}

void revoke_subscription(db::Database& db, double id) {
	db::execute(db, "UPDATE push_subscriptions SET revoked_at = datetime('now') WHERE id = ?", { id });
}

}
