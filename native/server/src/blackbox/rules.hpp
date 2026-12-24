// Domain: concordia-integration
#pragma once
//判断ルールの表 (blackbox_rules)
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::blackbox {

//候補 (まだ使わず、LLM の答えと突き合わせるだけ) → 試し (使うが、毎回人が見る) → 卒業 (そのまま使う)。撤回したものは使わず、同じ中身の再提案も受けない
enum class RuleState { candidate, trial, graduated, retired };

//表と API に出る名前 ("candidate" "trial" "auto" "retired")
[[nodiscard]] const char* to_text(RuleState state);
[[nodiscard]] std::optional<RuleState> parse_rule_state(std::string_view text);

struct Rule {
	std::string id;
	std::string domain;
	std::string description;
	portus::Json when;
	portus::Json output;
	double confidence = 0;
	RuleState state = RuleState::candidate;
	std::string source;
	std::int64_t approvals = 0;
	std::int64_t rejections = 0;
	std::int64_t shadow_agreements = 0;		//候補が、LLM か卒業したルールの答えと一致した回数
	std::int64_t shadow_conflicts = 0;
	std::int64_t proposals = 0;				//同じ中身が提案された回数
	std::string fingerprint;
	double priority = 0;
	std::string created_at;
	std::string updated_at;
};

struct RuleDraft {
	std::string description;
	portus::Json when;
	portus::Json output;
	std::optional<double> confidence = {};
	std::optional<double> priority = {};
};

//使う順 (優先度の高いもの、古いものから)
[[nodiscard]] std::vector<Rule> list_rules(db::Database& db, const std::string& domain);
[[nodiscard]] std::optional<Rule> find_rule(db::Database& db, const std::string& id);
[[nodiscard]] std::optional<Rule> find_rule_by_fingerprint(db::Database& db, const std::string& domain, const std::string& fingerprint);
Rule insert_rule(db::Database& db, const std::string& domain, const RuleDraft& draft, RuleState state, const char* source);
//状態・回数・確信度を書き、今の行を返す
Rule save_rule(db::Database& db, const Rule& rule);

[[nodiscard]] portus::Json to_json(const Rule& rule);

}
