// Domain: location-and-presence
//OwnTracks から届く位置。1 行目が宛先、残りが中身
#include <cmath>
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "mqtt/location_message.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string_view input = fuzz::text(data, size);
	const std::size_t end = input.find('\n');
	const std::string_view topic = input.substr(0, end);
	const std::string_view payload = end == std::string_view::npos ? std::string_view() : input.substr(end + 1);
	(void)mqtt::matches_topic(topic, "owntracks/+/+");
	(void)mqtt::matches_topic("owntracks/a/b", topic);
	try {
		if (const auto fix = mqtt::read_location(topic, payload, "me")) fuzz::require(std::isfinite(fix->at.latitude) && std::isfinite(fix->at.longitude), "場所が数でない");
	} catch (const std::out_of_range&) {		//日付の範囲を超えた時刻
	}
	return 0;
}
