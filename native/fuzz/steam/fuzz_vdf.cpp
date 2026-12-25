// Domain: activity-tracking
//Steam の設定のファイル
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "steam/vdf.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	try {
		(void)steam::at_any_case(steam::parse_vdf(fuzz::utf8(data, size)), "AppState").dump();
	} catch (const std::runtime_error&) {		//深すぎる入れ子
	}
	return 0;
}
