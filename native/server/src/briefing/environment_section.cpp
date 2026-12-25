// Domain: daily-briefing
#include <exception>
#include <stdexcept>
#include <string_view>

#include <lapilli/js_math.hpp>

#include "briefing/sections.hpp"
#include "js/coerce.hpp"
#include "net/known_service.hpp"
#include "weather/provider.hpp"

namespace memoria::server::briefing {

using portus::Json;

namespace {

constexpr const char* kKey = "environment";
constexpr const char* kHeading = "🌫 空気質・紫外線";
constexpr int kTimeoutMs = 12'000;

//欧州の大気質の指数 (AQI) の区切り
const char* air_word(double index) {
	if (index <= 20) return "良い";
	if (index <= 40) return "まずまず";
	if (index <= 60) return "やや悪い";
	if (index <= 80) return "悪い";
	if (index <= 100) return "非常に悪い";
	return "極めて悪い";
}

const char* uv_word(double index) {
	if (index < 3) return "弱い";
	if (index < 6) return "中程度";
	if (index < 8) return "強い";
	if (index < 11) return "非常に強い";
	return "極端";
}

std::string whole(const Json& value) {
	return js::to_string(lapilli::js_math::js_round(js::to_number(value)));
}

Json fetch_air(const geo::Point& at, const OpenData& outside) {
	const portus::FetchResponse response = net::call_service({
		.url = net::service_base(outside.env, "MEMORIA_AIR_QUALITY_BASE", "https://air-quality-api.open-meteo.com") + "/v1/air-quality?" + weather::form_encoded({
			{ "latitude", js::to_string(at.latitude) }, { "longitude", js::to_string(at.longitude) },
			{ "current", "pm2_5,pm10,european_aqi,uv_index,grass_pollen,birch_pollen,ragweed_pollen" }, { "timezone", "auto" },
		}),
		.headers = {}, .body = {}, .timeout_ms = kTimeoutMs,
	}, outside.stop);
	if (!response.ok()) throw std::runtime_error("air-quality: " + std::to_string(response.status) + " " + portus::status_text(response.status));
	const Json answer = net::service_json(response);
	const Json& current = js::property(answer, "current");
	if (!js::truthy(current)) throw std::runtime_error("air-quality: no current data");
	return current;
}

std::vector<std::string> air_lines(const Json& air) {
	std::vector<std::string> lines;
	const Json& index = air.at("european_aqi");
	const std::string dust = air.at("pm2_5").is_null() ? "" : "PM2.5 " + whole(air.at("pm2_5")) + "µg/m³";
	if (!index.is_null()) lines.push_back("大気質 AQI " + whole(index) + "（" + air_word(js::to_number(index)) + "）" + (dust.empty() ? "" : "　" + dust));
	else if (!dust.empty()) lines.push_back(dust);

	if (const Json& uv = air.at("uv_index"); !uv.is_null()) {
		const double value = js::to_number(uv);
		lines.push_back("UV指数 " + lapilli::js_math::js_to_fixed(value, 1) + "（" + uv_word(value) + "）");
	}

	constexpr struct { const char* field; const char* name; } kPollens[] = { { "grass_pollen", "イネ科 " }, { "birch_pollen", "シラカバ " }, { "ragweed_pollen", "ブタクサ " } };
	std::string pollens;
	for (const auto& [field, name] : kPollens) {
		if (!air.at(field).is_null()) pollens += (pollens.empty() ? "" : "・") + (name + whole(air.at(field)));
	}
	if (!pollens.empty()) lines.push_back("花粉 " + pollens + "（粒/m³）");
	if (lines.empty()) lines.emplace_back("（環境データを取得できませんでした）");
	return lines;
}

}

Section environment_section(const geo::Point& at, const OpenData& outside) {
	try {
		return { kKey, kHeading, air_lines(fetch_air(at, outside)) };
	} catch (const std::exception& error) {
		return { kKey, kHeading, { std::string("⚠️ 取得失敗（") + error.what() + "）" }, true };
	}
}

}
