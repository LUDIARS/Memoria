// Domain: plugin-framework
//MCP の 1 行と、フックの標準入力
#include "../fuzz_input.hpp"
#include "hooks/prompt_event.hpp"
#include "protocol.hpp"

using namespace memoria;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::int64_t kNowMs = 1'800'000'000'000;
	const std::string_view text = fuzz::text(data, size);
	if (const auto call = mcp::read_call(text)) (void)mcp::needs_memoria(*call);
	for (const auto source : { mcp::hooks::PromptSource::claude_code, mcp::hooks::PromptSource::codex }) {
		if (const auto event = mcp::hooks::prompt_event(source, text, kNowMs)) (void)event->dump();
	}
	return 0;
}
