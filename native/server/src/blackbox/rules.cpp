// Domain: concordia-integration
#include "blackbox/rules.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>

#include <portus/id.hpp>
#include <portus/util.hpp>

#include "blackbox/fingerprint.hpp"
#include "db/json_row.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::blackbox {

using portus::Json;

namespace {

constexpr double kDefaultConfidence = 0.7;

struct StateName {
	RuleState state;
	const char* text;
};
constexpr StateName kStates[] = {
	{ RuleState::candidate, "candidate" }, { RuleState::trial, "trial" }, { RuleState::graduated, "auto" }, { RuleState::retired, "retired" },
};

std::int64_t count(const Json& row, const char* column) {
	return static_cast<std::int64_t>(row.at(column).as_number());
}

Rule rule_of(const Json& row) {
	Rule rule;
	rule.id = row.at("id").as_string();
	rule.domain = row.at("domain").as_string();
	rule.description = row.at("description").as_string();
	rule.when = Json::parse(row.at("when_json").as_string());
	const std::string& output = row.at("output_json").as_string();
	rule.output = output.empty() ? Json() : Json::parse(output);
	rule.confidence = row.at("confidence").as_number();
	const std::optional<RuleState> state = parse_rule_state(row.at("state").as_string());
	if (!state) throw std::runtime_error("blackbox rule " + rule.id + " has an unknown state");
	rule.state = *state;
	rule.source = row.at("source").as_string();
	rule.approvals = count(row, "approvals");
	rule.rejections = count(row, "rejections");
	rule.shadow_agreements = count(row, "shadow_agreements");
	rule.shadow_conflicts = count(row, "shadow_conflicts");
	rule.proposals = count(row, "proposals");
	rule.fingerprint = row.at("fingerprint").as_string();
	rule.priority = row.at("priority").as_number();
	rule.created_at = row.at("created_at").as_string();
	rule.updated_at = row.at("updated_at").as_string();
	return rule;
}

std::optional<Rule> first_rule(db::Database& db, const char* sql, const std::vector<Json>& values) {
	const Json row = db::select_one(db, sql, values);
	if (row.is_null()) return std::nullopt;
	return rule_of(row);
}

Rule reread(db::Database& db, const std::string& id) {
	std::optional<Rule> rule = find_rule(db, id);
	if (!rule) throw std::runtime_error("blackbox rule " + id + " is gone");
	return *std::move(rule);
}

std::string now_text() {
	return js::iso_string(static_cast<double>(portus::now_ms()));
}

}

const char* to_text(RuleState state) {
	return std::ranges::find(kStates, state, &StateName::state)->text;
}

std::optional<RuleState> parse_rule_state(std::string_view text) {
	const auto found = std::ranges::find_if(kStates, [text](const StateName& name) { return name.text == text; });
	if (found == std::end(kStates)) return std::nullopt;
	return found->state;
}

std::vector<Rule> list_rules(db::Database& db, const std::string& domain) {
	std::vector<Rule> rules;
	const Json rows = db::select_all(db, "SELECT * FROM blackbox_rules WHERE domain = ? ORDER BY priority DESC, created_at ASC", { domain });
	for (const Json& row : rows.items()) rules.push_back(rule_of(row));
	return rules;
}

std::optional<Rule> find_rule(db::Database& db, const std::string& id) {
	return first_rule(db, "SELECT * FROM blackbox_rules WHERE id = ?", { id });
}

std::optional<Rule> find_rule_by_fingerprint(db::Database& db, const std::string& domain, const std::string& fingerprint) {
	return first_rule(db, "SELECT * FROM blackbox_rules WHERE domain = ? AND fingerprint = ? LIMIT 1", { domain, fingerprint });
}

Rule insert_rule(db::Database& db, const std::string& domain, const RuleDraft& draft, RuleState state, const char* source) {
	const std::string id = portus::uuidv4();
	const std::string now = now_text();
	db::execute(db, R"sql(
		INSERT INTO blackbox_rules (id, domain, description, when_json, output_json, confidence, state, source,
			approvals, rejections, shadow_agreements, shadow_conflicts, proposals, fingerprint, priority, created_at, updated_at)
		VALUES (?, ?, ?, ?, ?, ?, ?, ?, 0, 0, 0, 0, 1, ?, ?, ?, ?)
	)sql", {
		id, domain, draft.description, draft.when.dump(), draft.output.dump(), draft.confidence.value_or(kDefaultConfidence), to_text(state), source,
		rule_fingerprint(draft.when, draft.output), draft.priority.value_or(0), now, now,
	});
	return reread(db, id);
}

Rule save_rule(db::Database& db, const Rule& rule) {
	db::execute(db, R"sql(
		UPDATE blackbox_rules SET state = ?, approvals = ?, rejections = ?, shadow_agreements = ?, shadow_conflicts = ?, proposals = ?, confidence = ?, updated_at = ?
		WHERE id = ?
	)sql", { to_text(rule.state), rule.approvals, rule.rejections, rule.shadow_agreements, rule.shadow_conflicts, rule.proposals, rule.confidence, now_text(), rule.id });
	return reread(db, rule.id);
}

Json to_json(const Rule& rule) {
	return Json::object({
		{ "id", rule.id }, { "domain", rule.domain }, { "description", rule.description }, { "when", rule.when }, { "output", rule.output },
		{ "confidence", rule.confidence }, { "state", to_text(rule.state) }, { "source", rule.source },
		{ "approvals", rule.approvals }, { "rejections", rule.rejections },
		{ "shadowAgreements", rule.shadow_agreements }, { "shadowConflicts", rule.shadow_conflicts },
		{ "proposals", rule.proposals }, { "fingerprint", rule.fingerprint }, { "priority", rule.priority },
		{ "createdAt", rule.created_at }, { "updatedAt", rule.updated_at },
	});
}

}
