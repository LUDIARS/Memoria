// Domain: memo-and-diary
//日記の行に入った JSON と、日付
#include "../fuzz_input.hpp"
#include "diary/sections.hpp"
#include "diary/sidecars.hpp"
#include "http/request.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	(void)diary::parse_large_column(text).dump();
	(void)diary::is_section_source(text);
	(void)http::looks_like_date(text);
	return 0;
}
