// Domain: location-and-presence
#include "mqtt/location_message.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "js/date_parse.hpp"
#include "payload.hpp"		//native/owntracks/message

namespace memoria::server::mqtt {

namespace {

//text の頭から、次の "/" までを取り出す
std::string_view take_level(std::string_view& text) {
	const std::size_t end = std::min(text.find('/'), text.size());
	const std::string_view level = text.substr(0, end);
	text.remove_prefix(end);
	return level;
}

}

bool matches_topic(std::string_view topic, std::string_view filter) {
	for (;;) {
		const std::string_view wanted = take_level(filter);
		if (wanted == "#") return true;
		if (const std::string_view level = take_level(topic); wanted != "+" && wanted != level) return false;
		if (filter.empty() || topic.empty()) return filter.empty() == topic.empty() || filter == "/#";
		filter.remove_prefix(1);
		topic.remove_prefix(1);
	}
}

std::optional<locations::Fix> read_location(std::string_view topic, std::string_view payload, const std::string& owner) {
	constexpr double kMsPerSecond = 1000;
	const std::optional<owntracks::OwntracksTopic> sender = owntracks::parse_owntracks_topic(topic);
	if (!sender) return std::nullopt;
	std::optional<owntracks::DecodedPayload> decoded = owntracks::decode_owntracks_payload(payload);
	if (!decoded) return std::nullopt;
	const std::optional<owntracks::OwntracksLocation> sent = owntracks::parse_owntracks_location(decoded->json);
	if (!sent) return std::nullopt;
	return locations::Fix{
		.user_id = owner, .device_id = sender->device, .recorded_at = js::iso_string(sent->tst * kMsPerSecond), .at = { sent->lat, sent->lon },
		.accuracy_m = sent->acc, .altitude_m = sent->alt, .velocity_kmh = sent->vel, .course_deg = sent->cog, .battery_pct = sent->batt,
		.conn = sent->conn, .raw_json = std::move(decoded->text),
	};
}

}
