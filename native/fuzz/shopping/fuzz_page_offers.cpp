// Domain: shopping-search
//店のページの品と値段
#include "../fuzz_input.hpp"
#include "shopping/offer_text.hpp"
#include "shopping/page_offers.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::size_t kMostOffers = 100;
	const std::string html = fuzz::utf8(data, size);
	const shopping::Source source{ .id = "s", .name = "店", .kind = "online", .page_url = "https://shop.test/", .search_url = std::nullopt, .shipping_mode = "page", .flat_shipping_yen = std::nullopt };
	const shopping::PageOrigin page{ .url = source.page_url, .observed_at = "2026-01-02T03:04:05.000Z" };
	fuzz::require(shopping::read_offers(html, source, page, std::nullopt).size() <= kMostOffers, "品が 100 件を超えた");
	(void)shopping::read_offers(html, source, page, "米 5kg");
	(void)shopping::yen_in(html);
	(void)shopping::find_sale_label(html);
	return 0;
}
