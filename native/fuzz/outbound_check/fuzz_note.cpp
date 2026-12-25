// Domain: hub-ai-article-sharing
//外へ出す前に調べる文
#include "../fuzz_input.hpp"
#include "outbound_check/adult_content.hpp"
#include "outbound_check/forbidden_terms.hpp"
#include "outbound_check/sensitive_content.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	const auto [title, body] = fuzz::halves(text);
	const outbound_check::Fields fields{ { "title", title }, { "body", body } };
	(void)outbound_check::find_sensitive_content(fields);
	(void)outbound_check::find_adult_content(fields);
	(void)outbound_check::find_forbidden_terms(fields, { "禁じた語" });
	return 0;
}
