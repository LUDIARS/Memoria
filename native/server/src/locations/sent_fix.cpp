// Domain: location-and-presence
#include "locations/sent_fix.hpp"

#include <cmath>
#include <initializer_list>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::locations {

using portus::Json;

namespace {

constexpr double kMaxLatitude = 90;
constexpr double kMaxLongitude = 180;

//初めに見つかった、数の項目。文字列で書いた数は読まない
std::optional<double> first_number(const Json& body, std::initializer_list<const char*> names) {
	for (const char* name : names) {
		const Json& value = body.at(name);
		if (value.is_number() && std::isfinite(value.as_number())) return value.as_number();
	}
	return std::nullopt;
}

std::optional<std::string> device_of(const Json& body, const std::optional<std::string>& header_device) {
	if (auto name = js::string_only(body.at("device_id"))) return name;
	if (auto name = js::string_only(body.at("tid"))) return name;
	return header_device;
}

std::string time_of(const Json& body, std::int64_t now_ms) {
	constexpr double kMsPerSecond = 1000;
	if (const std::string& written = body.at("recorded_at").as_string(); !written.empty()) return written;
	const Json& seconds = body.at("tst");
	return js::iso_string(seconds.is_number() ? seconds.as_number() * kMsPerSecond : static_cast<double>(now_ms));
}

}

std::variant<Fix, std::string> read_sent_fix(const Json& body, const std::optional<std::string>& header_device, std::int64_t now_ms) {
	if (!body.is_object() && !body.is_array()) return std::string("json body required");
	const geo::Point at{ js::to_number(body.find("lat")), js::to_number(body.find("lon")) };
	if (!std::isfinite(at.latitude) || !std::isfinite(at.longitude)) return std::string("lat / lon required (number)");
	if (std::fabs(at.latitude) > kMaxLatitude || std::fabs(at.longitude) > kMaxLongitude) return std::string("lat / lon out of range");
	Fix fix;
	if (const std::string& user = body.at("user_id").as_string(); !user.empty()) fix.user_id = user;
	fix.device_id = device_of(body, header_device);
	fix.recorded_at = time_of(body, now_ms);
	fix.at = at;
	fix.accuracy_m = first_number(body, { "accuracy_m", "acc" });
	fix.altitude_m = first_number(body, { "altitude_m", "alt" });
	fix.velocity_kmh = first_number(body, { "velocity_kmh", "vel" });
	fix.course_deg = first_number(body, { "course_deg", "cog" });
	fix.battery_pct = first_number(body, { "battery_pct", "batt" });
	fix.conn = js::string_only(body.at("conn"));
	fix.raw_json = body.dump();
	return fix;
}

}
