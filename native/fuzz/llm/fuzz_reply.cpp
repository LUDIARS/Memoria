// Domain: ai-hub
//LLM の返事。よそのページの文が混ざるので、形は信じない
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "ai_hub/reply_text.hpp"
#include "books/llm_bibliography.hpp"
#include "books/suggest_prompt.hpp"
#include "diary/work_content.hpp"
#include "llm/fenced_reply.hpp"
#include "llm/reply_json.hpp"
#include "recommendations/synthesis.hpp"
#include "rss/prompts.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string reply = fuzz::utf8(data, size);
	try {
		(void)llm::parse_fenced(reply).dump();
	} catch (const std::runtime_error&) {		//JSON でない返事
	}
	(void)llm::array_in_reply(reply).dump();
	(void)ai_hub::find_json_array(reply);
	(void)ai_hub::split_article(reply, "題");
	(void)ai_hub::repair_article(reply, "題");
	(void)books::read_guess(reply, "題");
	(void)books::read_proposals(reply);
	(void)diary::read_work_content(reply);
	(void)recommendations::read_recommendations(reply, portus::Json::array());
	if (const auto judgement = rss::read_judgement(reply)) fuzz::require(judgement->score >= 0 && judgement->score <= 1, "点が 0〜1 の外");
	(void)rss::read_summary(reply);
	(void)rss::read_digest(reply);
	return 0;
}
