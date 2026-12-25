// Domain: environment-sensing
//写真のファイル (JPEG・PNG・WebP・HEIF の撮った時刻と場所)
#include <cmath>

#include "../fuzz_input.hpp"
#include "photo_meta/photo_meta.hpp"
#include "photo_meta/written_time.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr double kMostLat = 90;
	constexpr double kMostLon = 180;
	const photo_meta::PhotoMeta meta = photo_meta::read_photo_meta(fuzz::text(data, size));
	if (meta.lat) fuzz::require(std::abs(*meta.lat) <= kMostLat, "緯度が範囲の外");
	if (meta.lon) fuzz::require(std::abs(*meta.lon) <= kMostLon, "経度が範囲の外");
	(void)photo_meta::parse_written_time(fuzz::text(data, size));
	return 0;
}
