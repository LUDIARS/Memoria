// Domain: concordia-integration
#pragma once
//判断の記録の表 (blackbox_decisions)
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::blackbox {

struct NewDecision {
	std::string domain;
	portus::Json input;
	portus::Json features;
	portus::Json output;
	std::optional<std::string> rule_id = {};		//無ければ LLM の判断
	double confidence = 0;
	std::string rationale;
	bool needs_review = true;
	portus::Json shadow = portus::Json::array();	//候補との突き合わせ [{ ruleId, agreed }]。LLM の判断が NG になったとき、数え直すのに使う
};

//表と API に出る名前
[[nodiscard]] const char* source_text(bool is_by_rule);
[[nodiscard]] const char* status_text(bool needs_review);

std::int64_t record_decision(db::Database& db, const NewDecision& decision);
//API に出る形。無ければ null
[[nodiscard]] portus::Json find_decision(db::Database& db, double id);
void set_verdict(db::Database& db, double id, bool is_ok);
//人の OK / NG を待っている判断。新しい順
[[nodiscard]] portus::Json list_pending(db::Database& db, const std::optional<std::string>& domain, double limit);

}
