// Domain: concordia-integration
#pragma once
//成長型の判断 (Lapilli packages/blackbox の engine.ts): 使えるルールがあればそれで決め、無ければ LLM に聞く。
//LLM が出したルールの候補は、その後の判断と突き合わせて一致が続けば使い始め、人の OK が続けば卒業する
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "blackbox/rules.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::blackbox {

struct Question {
	std::string domain;
	portus::Json input;			//記録に残すだけ
	portus::Json features;		//ルールが見る { 名前: 数か文字列か真偽 }
};

//LLM の答え
struct Judgement {
	portus::Json output;
	double confidence = 0;
	std::string rationale;
	std::optional<RuleDraft> proposed_rule = {};
};

struct Decision {
	std::int64_t id = 0;
	portus::Json output;
	bool is_by_rule = false;
	bool needs_review = true;
	std::string rationale;
};

class Engine {
public:
	explicit Engine(db::SharedDatabase& database) : database_(database) {}

	//ask は、使えるルールが無いときだけ、DB の鍵を持たずに呼ぶ
	[[nodiscard]] Decision decide(const Question& question, const std::function<Judgement()>& ask);

	struct VerdictResult {
		bool is_found = false;
		std::optional<Rule> updated_rule = {};
	};
	//人の OK / NG。ルールの判断ならそのルールの信用が変わり、LLM の判断への NG は、それを手本に数えた候補の回数を直す
	VerdictResult record_verdict(double decision_id, bool is_ok);

private:
	db::SharedDatabase& database_;
};

}
