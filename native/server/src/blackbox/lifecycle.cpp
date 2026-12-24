// Domain: concordia-integration
#include "blackbox/lifecycle.hpp"

#include <algorithm>

namespace memoria::server::blackbox {

namespace {

constexpr std::int64_t kRejectionsToRetire = 3;
constexpr std::int64_t kAgreementsToTry = 3;		//食い違いが無いまま一致がこの数で、候補 → 試し
constexpr std::int64_t kConflictsToRetire = 2;

RuleState candidate_state(const Rule& rule) {
	if (rule.shadow_conflicts >= kConflictsToRetire) return RuleState::retired;
	if (rule.shadow_conflicts == 0 && rule.shadow_agreements >= kAgreementsToTry) return RuleState::trial;
	return RuleState::candidate;
}

}

bool is_live(RuleState state) {
	return state == RuleState::trial || state == RuleState::graduated;
}

bool count_shadow(Rule& rule, std::int64_t agreements, std::int64_t conflicts) {
	if (rule.state != RuleState::candidate) return false;
	rule.shadow_agreements = std::max<std::int64_t>(0, rule.shadow_agreements + agreements);
	rule.shadow_conflicts = std::max<std::int64_t>(0, rule.shadow_conflicts + conflicts);
	rule.state = candidate_state(rule);
	return true;
}

void count_verdict(Rule& rule, bool is_ok) {
	if (is_ok) {
		++rule.approvals;
		if (rule.state == RuleState::trial && rule.approvals >= kApprovalsToGraduate) rule.state = RuleState::graduated;
		return;
	}
	++rule.rejections;
	if (rule.rejections >= kRejectionsToRetire) rule.state = RuleState::retired;
}

}
