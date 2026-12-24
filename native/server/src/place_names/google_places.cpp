// Domain: location-and-presence
#include "place_names/google_places.hpp"

#include <cstddef>
#include <exception>
#include <string_view>
#include <utility>

#include <portus/http_message.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/known_service.hpp"

namespace memoria::server::place_names {

using portus::Json;

namespace {

constexpr double kNearbyRadiusM = 20;
constexpr int kTimeoutMs = 5000;
constexpr std::size_t kMaxErrorBodyUnits = 400;

//url は控えに残すもの (鍵を伏せたもの)
Json ask(const net::ServiceCall& call, const std::string& shown_url, const runtime::StopFlag& stop, RecentErrors& errors) {
	portus::FetchResponse response;
	try {
		response = net::call_service(call, stop);
	} catch (const std::exception& error) {
		errors.add("fetch", Json::object({ { "url", shown_url }, { "error", std::string("FetchError: ") + error.what() } }));
		return {};
	}
	if (!response.ok()) {
		errors.add("http", Json::object({
			{ "url", shown_url }, { "status", response.status }, { "statusText", portus::status_text(response.status) },
			{ "body", js::slice_units(portus::utf8_decode_lossy(response.body), kMaxErrorBodyUnits) },
		}));
		return {};
	}
	try {
		return net::service_json(response);
	} catch (const std::exception& error) {
		errors.add("fetch", Json::object({ { "url", shown_url }, { "error", std::string("SyntaxError: ") + error.what() } }));
		return {};
	}
}

//"日本、〒000-0000 …" の頭の「日本、」は要らない
std::string without_country(std::string_view address) {
	constexpr std::string_view kCountry = "日本、";
	if (!address.starts_with(kCountry)) return std::string(address);
	address.remove_prefix(kCountry.size());
	//ecma_trim は両側を落とすので、頭だけを落とした長さをここで求める
	const std::string_view trimmed = portus::ecma_trim(address);
	return std::string(trimmed.empty() ? trimmed : address.substr(static_cast<std::size_t>(trimmed.data() - address.data())));
}

}

GooglePlaces::GooglePlaces(const EnvLookup& env, runtime::StopFlag stop, RecentErrors& errors)
	: places_base_(net::service_base(env, "MEMORIA_GOOGLE_PLACES_BASE", "https://places.googleapis.com")),
	  geocode_base_(net::service_base(env, "MEMORIA_GOOGLE_MAPS_BASE", "https://maps.googleapis.com")), stop_(std::move(stop)), errors_(errors) {}

std::optional<Place> GooglePlaces::nearby(const geo::Point& at, const std::string& api_key) const {
	const net::ServiceCall call{
		.url = places_base_ + "/v1/places:searchNearby",
		.headers = { { "X-Goog-Api-Key", api_key }, { "X-Goog-FieldMask", "places.displayName,places.formattedAddress,places.shortFormattedAddress" } },
		.body = Json::object({
			{ "maxResultCount", 1 },
			{ "locationRestriction", Json::object({
				{ "circle", Json::object({
					{ "center", Json::object({ { "latitude", at.latitude }, { "longitude", at.longitude } }) }, { "radius", kNearbyRadiusM },
				}) },
			}) },
			{ "languageCode", "ja" }, { "regionCode", "JP" },
		}),
		.timeout_ms = kTimeoutMs,
	};
	const Json answer = ask(call, call.url, stop_, errors_);
	const Json::Array& places = answer.at("places").items();
	if (places.empty()) return std::nullopt;
	const Json& first = places.front();
	const Json& short_address = first.at("shortFormattedAddress");
	return Place{ js::string_only(first.at("displayName").at("text")), js::string_only(short_address.is_null() ? first.at("formattedAddress") : short_address) };
}

std::optional<std::string> GooglePlaces::address_of(const geo::Point& at, const std::string& api_key) const {
	const auto look_up = [&](const char* result_type) {
		const std::string url = geocode_base_ + "/maps/api/geocode/json?latlng=" + js::to_string(at.latitude) + "," + js::to_string(at.longitude) + "&language=ja" + result_type + "&key=";
		return ask({ .url = url + portus::percent_encode_component(api_key), .headers = {}, .body = {}, .timeout_ms = kTimeoutMs }, url + "***", stop_, errors_);
	};
	const auto has_result = [](const Json& answer) { return answer.at("status") == Json("OK") && !answer.at("results").items().empty(); };
	Json answer = look_up("&result_type=street_address|premise|point_of_interest|establishment");
	if (!has_result(answer)) answer = look_up("");		//細かい種類で見つからなければ、全部の種類から
	if (has_result(answer)) {
		const std::optional<std::string> address = js::string_only(answer.at("results").items().front().at("formatted_address"));
		return address && !address->empty() ? std::optional(without_country(*address)) : std::nullopt;
	}
	const Json& status = answer.at("status");
	if (answer.is_null() || status == Json("OK") || status == Json("ZERO_RESULTS")) return std::nullopt;
	Json details = Json::object();
	if (answer.find("status")) details.set("status", status);
	const Json& message = answer.at("error_message");
	details.set("error_message", message.is_null() ? Json("") : message);
	errors_.add("geocode", details);
	return std::nullopt;
}

}
