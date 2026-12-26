// Domain: ai-hub
//Concordia が返した委託の姿と、タスクの文から組み直す頼み
#include <exception>
#include <stdexcept>

#include <portus/json.hpp>

#include "../fuzz_input.hpp"
#include "agents/delegation.hpp"

using namespace memoria;
using namespace memoria::server;
using portus::Json;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	try {
		if (const auto delegation = agents::read_delegation(Json::parse(text))) {
			fuzz::require(!delegation->id.empty(), "番号の無い委託を読めたことにした");
			fuzz::require(!agents::outlook_of(delegation->state).status.empty(), "状態の見せ方が無い");
		}
	} catch (const std::exception&) {		//JSON でない
	}
	try {
		const std::string body = agents::delegation_body(Json::object({ { "title", text }, { "details", text } }), Json::object({ { "name", "p" }, { "path", text }, { "rules", text } }));
		const agents::Submission submission = agents::submission_of(Json::object({ { "id", 1 }, { "started_at", "2026-01-01 00:00:00" }, { "prompt", body } }));
		fuzz::require(submission.project == "p" && !submission.title.empty() && submission.body == body, "行の文から、同じ頼みを組み直せない");
		fuzz::require(submission.title.find('\n') == std::string::npos, "題に改行が残った");
	} catch (const std::runtime_error&) {	//題が無いか、長すぎる
	}
	return 0;
}
