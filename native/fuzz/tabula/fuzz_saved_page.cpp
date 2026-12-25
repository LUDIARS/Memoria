// Domain: tabula-integration
//保存した会話と Notion のページ
#include "../fuzz_input.hpp"
#include "tabula/saved_page.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string html = fuzz::utf8(data, size);
	for (const char* source : { "chatgpt", "claude", "gemini" }) (void)tabula::read_chat_page(html, source).parts.dump();
	(void)tabula::read_notion_page(html).parts.dump();
	return 0;
}
