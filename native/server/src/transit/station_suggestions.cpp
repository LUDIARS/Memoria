// Domain: transit-rides
#include "transit/station_suggestions.hpp"

#include <cstddef>
#include <stdexcept>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/known_service.hpp"

namespace memoria::server::transit {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 9'000;		//画面とほかのサービスは 10 秒で諦めるので、それより先に答える
constexpr std::size_t kMaxErrorBodyUnits = 200;

Json describe(const Json& prediction) {
	const Json& parts = prediction.at("structuredFormat");
	const Json& main = parts.at("mainText").at("text");
	const Json& whole = prediction.at("text").at("text");
	Json out = Json::object({ { "code", "place_id:" + js::to_string(prediction.at("placeId")) }, { "name", !main.is_null() ? main : whole.is_null() ? Json("") : whole } });
	if (const Json* secondary = parts.at("secondaryText").find("text")) out.set("secondary", *secondary);
	return out;
}

}

Json suggest_stations(const EnvLookup& env, const std::string& api_key, const std::string& name, const runtime::StopFlag& stop) {
	if (api_key.empty()) throw std::runtime_error("maps.api_key 未設定 (設定 → AI / 連携 から登録)");
	const portus::FetchResponse response = net::call_service({
		.url = net::service_base(env, "MEMORIA_GOOGLE_PLACES_BASE", "https://places.googleapis.com") + "/v1/places:autocomplete",
		.headers = {
			{ "X-Goog-Api-Key", api_key },
			{ "X-Goog-FieldMask", "suggestions.placePrediction.placeId,suggestions.placePrediction.text,suggestions.placePrediction.structuredFormat" },
		},
		.body = Json::object({
			{ "input", portus::ecma_trim(name) }, { "languageCode", "ja" }, { "regionCode", "JP" },
			{ "includedPrimaryTypes", Json::array({ "train_station", "subway_station", "transit_station", "bus_station", "light_rail_station" }) },
		}),
		.timeout_ms = kTimeoutMs,
	}, stop);
	if (!response.ok()) {
		throw std::runtime_error("places autocomplete: " + std::to_string(response.status) + " " + js::slice_units(portus::utf8_decode_lossy(response.body), kMaxErrorBodyUnits));
	}
	const Json answer = net::service_json(response);
	Json stations = Json::array();
	for (const Json& suggestion : js::property(answer, "suggestions").items()) {
		const Json& prediction = js::property(suggestion, "placePrediction");
		if (js::truthy(prediction.at("placeId"))) stations.push_back(describe(prediction));
	}
	return stations;
}

}
