// Domain: plugin-framework
//画面から窓への依頼、窓の大きさの控え、開く番地
#include "../fuzz_input.hpp"
#include "page_address.hpp"
#include "page_bridge.hpp"
#include "window_placement.hpp"

using namespace memoria;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string_view text = fuzz::text(data, size);
	(void)desktop::read_bridge_request(text);
	if (const auto placement = desktop::read_placement(text)) {
		fuzz::require(desktop::read_placement(desktop::write_placement(*placement)) == placement, "控えを書いて読み直すと変わる");
		(void)desktop::placement_on({ { .area = { .left = 0, .top = 0, .width = 1920, .height = 1040 }, .dpi = desktop::kPlainDpi } }, placement);
	}
	(void)desktop::port_from_text(text);
	(void)desktop::new_window_destination(text);
	return 0;
}
