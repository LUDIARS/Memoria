// Domain: environment-sensing
#pragma once
//天気の判断を LLM に頼み、JSON の返事から、答えと「次からルールにできる条件」を読む (server/weather/domains.ts の共通の所)
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "blackbox/engine.hpp"
#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::weather {

struct JudgementRequest {
	llm::Task task;
	std::string prompt;
	blackbox::Judgement fallback;		//返事が無いか、読めないときの答え。返事に無い項目もここから取る
	//返事から答えを読む。無ければ nullopt
	std::function<std::optional<portus::Json>(const portus::Json& reply)> read_output;
	runtime::StopFlag stop = {};
};

[[nodiscard]] blackbox::Judgement ask_judgement(llm::Runner& llm, const JudgementRequest& request);
//返事を読む所だけ
[[nodiscard]] blackbox::Judgement read_judgement(const std::string& reply, const JudgementRequest& request);

}
