#include "workplaces/place_lookup.hpp"

#include <cstddef>
#include <exception>
#include <stdexcept>

#include <portus/net.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::workplaces {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 10'000;
constexpr std::size_t kMaxAnswerBytes = 1024 * 1024;
constexpr std::size_t kMaxNameUnits = 120;
constexpr std::size_t kMaxAddressUnits = 240;

std::string setting_or(const settings::Values& values, std::string_view key, std::string_view fallback) {
	const std::string chosen = values.text(key);
	return chosen.empty() ? std::string(fallback) : chosen;
}

std::string request_url(const settings::Values& values, const geo::Point& at) {
	std::string base = setting_or(values, "places.api.url", "https://nominatim.openstreetmap.org/reverse");
	while (!base.empty() && base.back() == '/') base.pop_back();
	const auto number = [](double value) { return portus::percent_encode_component(js::to_string(Json(value))); };
	return base + "?format=jsonv2&zoom=18&addressdetails=1&lat=" + number(at.latitude) + "&lon=" + number(at.longitude);
}

//施設の名前を先に、無ければ道の名前や住所の頭
std::string name_of(const Json& answer) {
	if (js::truthy(answer.at("name"))) return js::to_string(answer.at("name"));
	const Json& address = answer.at("address");
	for (const char* part : { "amenity", "shop", "office", "building", "tourism", "leisure", "public_building", "road" }) {
		if (js::truthy(address.at(part))) return js::to_string(address.at(part));
	}
	const std::string& whole = answer.at("display_name").as_string();
	return whole.substr(0, whole.find(','));
}

Json describe(const Json& answer, const geo::Point& asked) {
	const auto number_or = [&](const char* key, double fallback) { return answer.at(key).is_null() ? fallback : js::to_number(answer.at(key)); };
	Json raw = Json::object();
	for (const char* key : { "osm_id", "type", "category" }) {
		if (const Json* value = answer.find(key)) raw.set(key, *value);
	}
	const Json& whole = answer.at("display_name");
	return Json::object({
		{ "name", js::slice_units(portus::ecma_trim(name_of(answer)), kMaxNameUnits) },
		{ "address", whole.is_null() ? "" : js::slice_units(js::to_string(whole), kMaxAddressUnits) },
		{ "latitude", number_or("lat", asked.latitude) }, { "longitude", number_or("lon", asked.longitude) },
		{ "raw", std::move(raw) },
	});
}

}

std::expected<Json, std::string> look_up_place(const settings::Values& values, const geo::Point& at, const runtime::StopFlag& stop) {
	portus::FetchRequest request;
	request.headers = {
		{ "User-Agent", setting_or(values, "places.api.ua", "Memoria/0.2 (workplace resolver)") }, { "Accept", "application/json" }, { "Accept-Language", "ja,en;q=0.5" },
	};
	request.timeout_ms = kTimeoutMs;
	request.max_response_bytes = kMaxAnswerBytes;
	request.return_redirects = true;		//転送は追わず、その状態を失敗として返す
	request.cancel = stop;
	try {
		const portus::FetchResponse response = portus::fetch(request_url(values, at), request);
		if (!response.ok()) return std::unexpected("place api " + std::to_string(response.status));
		const Json answer = Json::parse(portus::utf8_decode_lossy(response.body));
		if (answer.is_null()) throw std::runtime_error("empty answer");
		return describe(answer, at);
	} catch (const std::exception& error) {
		return std::unexpected(std::string("place api: ") + error.what());
	}
}

}
