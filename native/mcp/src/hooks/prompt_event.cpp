// Domain: plugin-framework
#include "hooks/prompt_event.hpp"

#include <string>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "byte_order_mark.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::mcp::hooks {

using portus::Json;

namespace {

constexpr std::size_t kMaxContentUnits = 240;

//value || null
Json or_null(const Json& value) {
	return server::js::truthy(value) ? value : Json();
}

}

std::optional<Json> prompt_event(PromptSource source, std::string_view payload, std::int64_t now_ms) {
	payload = without_byte_order_mark(payload);
	Json input;
	try {
		input = Json::parse(payload.empty() ? "{}" : payload);
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
	if (input.is_null()) return std::nullopt;
	const bool is_codex = source == PromptSource::codex;
	Json prompt = input.at("prompt");
	if (is_codex && !prompt.is_string()) prompt = input.at("user_prompt");		//Codex の版による違いに備える
	Json session = or_null(input.at("session_id"));
	if (is_codex && session.is_null()) session = or_null(input.at("sid"));
	const Json directory = or_null(input.at("cwd"));
	return Json::object({
		{ "kind", is_codex ? "codex_prompt" : "claude_code_prompt" },
		{ "ref_id", session.is_null() ? Json() : Json(server::js::to_string(session) + ":" + std::to_string(now_ms)) },
		{ "source", directory },
		{ "content", server::js::slice_units(prompt.as_string(), kMaxContentUnits) },
		{ "occurred_at", portus::iso_time(now_ms) },
		{ "metadata", Json::object({ { "cwd", directory }, { "session_id", session }, { "prompt_length", portus::utf16_length(prompt.as_string()) } }) },
	});
}

}
