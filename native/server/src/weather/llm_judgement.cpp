// Domain: environment-sensing
#include "weather/llm_judgement.hpp"

#include <cstddef>
#include <exception>
#include <utility>

#include "blackbox/condition.hpp"

namespace memoria::server::weather {

using blackbox::Judgement;
using blackbox::RuleDraft;
using portus::Json;

namespace {

constexpr int kTimeoutMs = 60'000;
constexpr double kDefaultRuleConfidence = 0.7;

//前置きの付いた返事から、最初の { から最後の } までを読む
std::optional<Json> object_in(const std::string& reply) {
	const std::size_t start = reply.find('{');
	const std::size_t end = reply.rfind('}');
	if (start == std::string::npos || end == std::string::npos || end < start) return std::nullopt;
	try {
		return Json::parse(std::string_view(reply).substr(start, end - start + 1));
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

//条件の形が違う候補は、無かったことにする (判断そのものは使える)
std::optional<RuleDraft> proposed_rule(const Json& proposal, const Json& output) {
	if (!proposal.is_object()) return std::nullopt;
	const Json& description = proposal.at("description");
	try {
		return RuleDraft{
			.description = description.is_string() ? description.as_string() : "LLM 提案ルール",
			.when = blackbox::checked_condition(proposal.find("when")),
			.output = proposal.at("output").is_null() ? output : proposal.at("output"),
			.confidence = proposal.at("confidence").as_number(kDefaultRuleConfidence),
		};
	} catch (const std::exception&) {
		return std::nullopt;
	}
}

}

Judgement read_judgement(const std::string& reply, const JudgementRequest& request) {
	Judgement judgement = request.fallback;
	const std::optional<Json> answer = object_in(reply);
	if (!answer) return judgement;
	if (std::optional<Json> output = request.read_output(*answer)) judgement.output = *std::move(output);
	judgement.confidence = answer->at("confidence").as_number(judgement.confidence);
	if (answer->at("rationale").is_string()) judgement.rationale = answer->at("rationale").as_string();
	judgement.proposed_rule = proposed_rule(answer->at("proposedRule"), judgement.output);
	return judgement;
}

Judgement ask_judgement(llm::Runner& llm, const JudgementRequest& request) {
	std::string reply;
	try {
		reply = llm.run({ .task = request.task, .prompt = request.prompt, .tools = {}, .timeout_ms = kTimeoutMs, .stop = request.stop });
	} catch (const std::exception&) {
		return request.fallback;		//失敗の理由は LLM の側のログに残る
	}
	return read_judgement(reply, request);
}

}
