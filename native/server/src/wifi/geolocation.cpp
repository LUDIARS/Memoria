// Domain: location-and-presence
#include "wifi/geolocation.hpp"

#include <cstddef>
#include <stdexcept>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/text.hpp"
#include "net/known_service.hpp"

namespace memoria::server::wifi {

using portus::Json;

namespace {

constexpr std::size_t kMaxErrorBodyUnits = 400;

Json describe(const AccessPoint& point) {
	Json out = Json::object({ { "macAddress", point.mac_address } });
	if (point.signal_dbm) out.set("signalStrength", *point.signal_dbm);
	return out;
}

}

Position geolocate(const EnvLookup& env, const std::string& api_key, const std::vector<AccessPoint>& points, const runtime::StopFlag& stop) {
	Json described = Json::array();
	for (const AccessPoint& point : points) described.push_back(describe(point));
	const portus::FetchResponse response = net::call_service({
		.url = net::service_base(env, "MEMORIA_GOOGLE_GEOLOCATION_BASE", "https://www.googleapis.com") + "/geolocation/v1/geolocate?key=" + portus::percent_encode_component(api_key),
		.headers = {},
		.body = Json::object({ { "considerIp", false }, { "wifiAccessPoints", std::move(described) } }),
	}, stop);
	if (!response.ok()) {
		throw std::runtime_error("google geolocation HTTP " + std::to_string(response.status) + ": " + js::slice_units(portus::utf8_decode_lossy(response.body), kMaxErrorBodyUnits));
	}
	const Json answer = net::service_json(response);
	const Json& latitude = answer.at("location").at("lat");
	const Json& longitude = answer.at("location").at("lng");
	const Json& accuracy = answer.at("accuracy");
	if (!latitude.is_number() || !longitude.is_number() || !accuracy.is_number()) throw std::runtime_error("google geolocation returned malformed body");
	return { { latitude.as_number(), longitude.as_number() }, accuracy.as_number() };
}

}
