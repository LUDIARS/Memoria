// Domain: concordia-integration
#include "blackbox/engine.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "blackbox/condition.hpp"
#include "blackbox/decisions.hpp"
#include "blackbox/fingerprint.hpp"
#include "blackbox/lifecycle.hpp"

namespace memoria::server::blackbox {

using lapilli::sqlite::Transaction;
using portus::Json;

namespace {

//条件の成り立つ候補を手本の答えと突き合わせ、回数と状態を進める
Json run_shadow(db::Database& db, const Question& question, const Json& teacher_output, const std::optional<std::string>& except_id) {
	const std::string expected = canonical_json(teacher_output);
	Json evaluations = Json::array();
	for (Rule& rule : list_rules(db, question.domain)) {
		if (rule.state != RuleState::candidate || rule.id == except_id || !evaluate(rule.when, question.features)) continue;
		const bool is_agreed = canonical_json(rule.output) == expected;
		evaluations.push_back(Json::object({ { "ruleId", rule.id }, { "agreed", is_agreed } }));
		if (count_shadow(rule, is_agreed ? 1 : 0, is_agreed ? 0 : 1)) save_rule(db, rule);
	}
	return evaluations;
}

std::string rule_rationale(const Rule& rule) {
	if (rule.state == RuleState::graduated) return "ルール「" + rule.description + "」で判定 (" + describe_condition(rule.when) + ")";
	return "ルール「" + rule.description + "」で先に判定しました — OK/NG をお願いします (承認 " + std::to_string(rule.approvals) + "/" + std::to_string(kApprovalsToGraduate) + ")";
}

Decision record(db::Database& db, NewDecision decision) {
	const std::int64_t id = record_decision(db, decision);
	return { id, std::move(decision.output), decision.rule_id.has_value(), decision.needs_review, std::move(decision.rationale) };
}

std::optional<Decision> decide_by_rule(db::Database& db, const Question& question) {
	const std::vector<Rule> rules = list_rules(db, question.domain);
	const auto found = std::ranges::find_if(rules, [&](const Rule& rule) { return is_live(rule.state) && evaluate(rule.when, question.features); });
	if (found == rules.end()) return std::nullopt;
	const Rule& rule = *found;
	const bool is_trusted = rule.state == RuleState::graduated;
	return record(db, {
		.domain = question.domain, .input = question.input, .features = question.features, .output = rule.output, .rule_id = rule.id,
		.confidence = rule.confidence, .rationale = rule_rationale(rule), .needs_review = !is_trusted,
		//手本にするのは卒業したルールだけ。試しのルールの答えは、まだ確かめている途中
		.shadow = is_trusted ? run_shadow(db, question, rule.output, std::nullopt) : Json::array(),
	});
}

//新しい候補を入れたときだけ、その番号を返す
std::optional<std::string> propose(db::Database& db, const std::string& domain, const RuleDraft& draft) {
	std::optional<Rule> known = find_rule_by_fingerprint(db, domain, rule_fingerprint(draft.when, draft.output));
	if (!known) return insert_rule(db, domain, draft, RuleState::candidate, "llm").id;
	if (known->state == RuleState::retired) return std::nullopt;
	++known->proposals;
	known->confidence = std::max(known->confidence, draft.confidence.value_or(0));
	save_rule(db, *known);
	return std::nullopt;
}

Decision learn_from(db::Database& db, const Question& question, const Judgement& judgement) {
	std::optional<std::string> proposed_id;
	if (judgement.proposed_rule) proposed_id = propose(db, question.domain, *judgement.proposed_rule);
	//いま入れた候補は自分の答えと一致するに決まっているので、突き合わせない
	Json shadow = run_shadow(db, question, judgement.output, proposed_id);
	return record(db, {
		.domain = question.domain, .input = question.input, .features = question.features, .output = judgement.output,
		.confidence = judgement.confidence, .rationale = "LLM が判定: " + judgement.rationale, .needs_review = true, .shadow = std::move(shadow),
	});
}

//手本の答えが NG だった。一致は食い違いへ数え直し、食い違いは取り消す
void undo_shadow(db::Database& db, const Json& evaluation) {
	std::optional<Rule> rule = find_rule(db, evaluation.at("ruleId").as_string());
	if (!rule) return;
	const bool was_agreed = evaluation.at("agreed").as_bool();
	if (count_shadow(*rule, was_agreed ? -1 : 0, was_agreed ? 1 : -1)) save_rule(db, *rule);
}

}

Decision Engine::decide(const Question& question, const std::function<Judgement()>& ask) {
	const auto in_transaction = [this](const auto& work) {
		return database_.with([&](db::Database& db) {
			Transaction tx(db);
			auto result = work(db);
			tx.commit();
			return result;
		});
	};
	if (std::optional<Decision> decided = in_transaction([&](db::Database& db) { return decide_by_rule(db, question); })) return *std::move(decided);
	const Judgement judgement = ask();
	return in_transaction([&](db::Database& db) { return learn_from(db, question, judgement); });
}

Engine::VerdictResult Engine::record_verdict(double decision_id, bool is_ok) {
	return database_.with([&](db::Database& db) -> VerdictResult {
		const Json decision = find_decision(db, decision_id);
		if (decision.is_null()) return {};
		VerdictResult result{ .is_found = true };
		if (const std::string& given = decision.at("verdict").as_string(); !given.empty()) {
			result.is_conflicting = (given == "ok") != is_ok;
			if (decision.at("source") == Json("rule")) result.updated_rule = find_rule(db, decision.at("ruleId").as_string());
			return result;
		}
		Transaction tx(db);
		set_verdict(db, decision_id, is_ok);
		if (decision.at("source") == Json("rule")) {
			if (std::optional<Rule> rule = find_rule(db, decision.at("ruleId").as_string())) {
				count_verdict(*rule, is_ok);
				result.updated_rule = save_rule(db, *rule);
			}
		} else if (!is_ok) {
			for (const Json& evaluation : decision.at("shadow").items()) undo_shadow(db, evaluation);
		}
		tx.commit();
		return result;
	});
}

}
