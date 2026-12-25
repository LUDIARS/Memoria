// Domain: line-integration
//LINE のトークの文と、確認のボタンの返事
#include "../fuzz_input.hpp"
#include "line/client.hpp"
#include "line_relay/commands.hpp"
#include "line_relay/messages.hpp"
#include "line_relay/text.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::size_t kShown = 40;
	const std::string text = fuzz::utf8(data, size);
	(void)line_relay::parse_command(text);
	(void)line_relay::parse_answer(text);
	fuzz::require(line_relay::count_characters(line_relay::first_characters(text, kShown)) <= kShown, "切った文が長い");
	(void)line_relay::one_line(text);
	for (const std::string& part : line::split_text(text, kShown)) fuzz::require(portus::utf8_valid(part), "分けた文が UTF-8 でない");
	return 0;
}
