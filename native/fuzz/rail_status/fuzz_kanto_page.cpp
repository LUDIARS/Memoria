// Domain: feed-ingestion
//運行情報のページ
#include <exception>

#include "../fuzz_input.hpp"
#include "rail_status/kanto_page.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	try {
		fuzz::require(!rail_status::parse_kanto_page(fuzz::utf8(data, size)).lines.empty(), "路線の無いページを読めたことにした");
	} catch (const std::exception&) {		//形の違うページ
	}
	return 0;
}
