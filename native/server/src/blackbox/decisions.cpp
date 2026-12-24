// Domain: concordia-integration
#include "blackbox/decisions.hpp"

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::blackbox {

using portus::Json;

namespace {

std::string now_text() {
	return js::iso_string(static_cast<double>(portus::now_ms()));
}

Json parsed_or(const Json& text, Json fallback) {
	return js::truthy(text) ? Json::parse(text.as_string()) : std::move(fallback);
}

Json decision_of(const Json& row) {
	return Json::object({
		{ "id", row.at("id") }, { "domain", row.at("domain") },
		{ "input", parsed_or(row.at("input_json"), {}) }, { "features", parsed_or(row.at("features_json"), Json::object()) }, { "output", parsed_or(row.at("output_json"), {}) },
		{ "source", row.at("source") }, { "ruleId", row.at("rule_id") }, { "confidence", row.at("confidence") }, { "rationale", row.at("rationale") },
		{ "status", row.at("status") }, { "verdict", row.at("verdict") }, { "shadow", parsed_or(row.at("shadow_json"), Json::array()) },
		{ "createdAt", row.at("created_at") }, { "reviewedAt", row.at("reviewed_at") },
	});
}

}

const char* source_text(bool is_by_rule) {
	return is_by_rule ? "rule" : "llm";
}

const char* status_text(bool needs_review) {
	return needs_review ? "pending_review" : "auto";
}

std::int64_t record_decision(db::Database& db, const NewDecision& decision) {
	return db::execute(db, R"sql(
		INSERT INTO blackbox_decisions (domain, input_json, features_json, output_json, source, rule_id, confidence, rationale, status, verdict, shadow_json, created_at, reviewed_at)
		VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, NULL, ?, ?, NULL)
	)sql", {
		decision.domain, decision.input.dump(), decision.features.dump(), decision.output.dump(), source_text(decision.rule_id.has_value()),
		decision.rule_id ? Json(*decision.rule_id) : Json(), decision.confidence, decision.rationale, status_text(decision.needs_review), decision.shadow.dump(), now_text(),
	}).last_insert_rowid;
}

Json find_decision(db::Database& db, double id) {
	const Json row = db::select_one(db, "SELECT * FROM blackbox_decisions WHERE id = ?", { id });
	return row.is_null() ? row : decision_of(row);
}

void set_verdict(db::Database& db, double id, bool is_ok) {
	db::execute(db, "UPDATE blackbox_decisions SET verdict = ?, reviewed_at = ? WHERE id = ?", { is_ok ? "ok" : "ng", now_text(), id });
}

Json list_pending(db::Database& db, const std::optional<std::string>& domain, double limit) {
	const Json rows = domain
		? db::select_all(db, "SELECT * FROM blackbox_decisions WHERE status='pending_review' AND verdict IS NULL AND domain=? ORDER BY created_at DESC LIMIT ?", { *domain, limit })
		: db::select_all(db, "SELECT * FROM blackbox_decisions WHERE status='pending_review' AND verdict IS NULL ORDER BY created_at DESC LIMIT ?", { limit });
	Json out = Json::array();
	for (const Json& row : rows.items()) out.push_back(decision_of(row));
	return out;
}

}
