// Domain: memo-and-diary
//ブックマークに保存するページ
#include "../fuzz_input.hpp"
#include "bookmarks/fetch_page.hpp"
#include "bookmarks/summarize.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string html = fuzz::utf8(data, size);
	fuzz::require(portus::utf8_valid(bookmarks::page_title(html)), "題が UTF-8 でない");
	fuzz::require(portus::utf8_valid(bookmarks::page_text(html)), "本文が UTF-8 でない");
	return 0;
}
