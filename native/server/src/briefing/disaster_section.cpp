// Domain: daily-briefing
#include <algorithm>
#include <cstddef>
#include <exception>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string_view>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "briefing/clock_text.hpp"
#include "briefing/sections.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "net/known_service.hpp"
#include "net/web_url.hpp"

namespace memoria::server::briefing {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 12'000;
constexpr int kRecentHours = 12;
constexpr double kMsPerHour = 3'600'000;

struct QuakeScale {
	double value;
	const char* name;
};
constexpr QuakeScale kQuakeScales[] = {
	{ 10, "1" }, { 20, "2" }, { 30, "3" }, { 40, "4" }, { 45, "5弱" }, { 50, "5強" }, { 55, "6弱" }, { 60, "6強" }, { 70, "7" },
};

const char* scale_name(double value) {
	const auto* found = std::ranges::find(kQuakeScales, value, &QuakeScale::value);
	return found == std::end(kQuakeScales) ? "不明" : found->name;
}

struct Warning {
	std::string_view code;
	const char* name;
};
//気象庁の警報・注意報の番号
constexpr Warning kWarnings[] = {
	{ "02", "暴風雪警報" }, { "03", "大雨警報" }, { "04", "洪水警報" }, { "05", "暴風警報" }, { "06", "大雪警報" }, { "07", "波浪警報" }, { "08", "高潮警報" },
	{ "10", "大雨注意報" }, { "12", "大雪注意報" }, { "13", "風雪注意報" }, { "14", "雷注意報" }, { "15", "強風注意報" }, { "16", "波浪注意報" }, { "17", "融雪注意報" },
	{ "18", "洪水注意報" }, { "19", "高潮注意報" }, { "20", "濃霧注意報" }, { "21", "乾燥注意報" }, { "22", "なだれ注意報" }, { "23", "低温注意報" }, { "24", "霜注意報" },
	{ "25", "着氷注意報" }, { "26", "着雪注意報" }, { "32", "大雨特別警報" }, { "33", "暴風特別警報" }, { "35", "大雪特別警報" }, { "36", "波浪特別警報" },
};

std::string warning_name(const std::string& code) {
	const auto* found = std::ranges::find(kWarnings, code, &Warning::code);
	return found == std::end(kWarnings) ? "警報・注意報(code " + code + ")" : found->name;
}

Json ask(const char* name, const std::string& url, const OpenData& outside) {
	const portus::FetchResponse response = net::call_service({ .url = url, .headers = {}, .body = {}, .timeout_ms = kTimeoutMs }, outside.stop);
	if (!response.ok()) throw std::runtime_error(std::string(name) + ": " + std::to_string(response.status));
	return net::service_json(response);
}

//values ?? []。並びでなければ、警報が無いと書かないように失敗にする
const Json::Array& entries(const Json& holder, const char* name) {
	const Json& values = js::property(holder, name);
	if (!values.is_null() && !values.is_array()) throw std::runtime_error("jma: unexpected payload");
	return values.items();
}

void add_warnings(Section& section, const std::string& area, const OpenData& outside) {
	try {
		const std::string address = net::service_base(outside.env, "MEMORIA_JMA_BASE", "https://www.jma.go.jp") + "/bosai/warning/data/warning/" + area + ".json";
		//設定に空白や日本語が書かれていても、送れる形にする
		const std::optional<net::WebUrl> url = net::parse_web_url(address);
		const Json answer = ask("jma", url ? url->href() : address, outside);
		std::vector<std::string> active;
		for (const Json& kind : entries(answer, "areaTypes")) {
			for (const Json& place : entries(kind, "areas")) {
				for (const Json& warning : entries(place, "warnings")) {
					const std::string code = js::property(warning, "code").as_string();
					const std::string& status = warning.at("status").as_string();
					if (code.empty() || code == "00" || status == "解除" || status == "発表警報・注意報はなし") continue;
					std::string name = warning_name(code);
					if (std::ranges::find(active, name) == active.end()) active.push_back(std::move(name));
				}
			}
		}
		if (active.empty()) {
			section.lines.emplace_back("☀️ 発表中の警報・注意報はありません");
			return;
		}
		std::string names;
		for (const std::string& name : active) names += (names.empty() ? "" : "・") + name;
		section.lines.push_back("⚠️ 発表中: " + names);
	} catch (const std::exception& error) {
		section.lines.push_back(std::string("⚠️ 気象警報の取得失敗（") + error.what() + "）");
		section.is_failed = true;
	}
}

//"2026/06/09 07:26:00" (日本時間)
std::optional<std::int64_t> parse_quake_time(std::string_view text) {
	constexpr std::string_view kShape = "0000/00/00 00:00:00";
	const std::string_view trimmed = portus::ecma_trim(text);
	const auto fits = [](char shape, char given) { return shape == '0' ? given >= '0' && given <= '9' : given == shape; };
	if (!std::ranges::equal(kShape, trimmed, fits)) return std::nullopt;
	std::string iso(trimmed);
	iso[4] = iso[7] = '-';
	iso[10] = 'T';
	return js::parse_date(iso + "+09:00");
}

//載せるほどの地震が無い・聞けなかったときは nullopt
std::optional<std::string> quake_line(double min_scale, const OpenData& outside) {
	try {
		const Json answer = ask("p2pquake", net::service_base(outside.env, "MEMORIA_P2PQUAKE_BASE", "https://api.p2pquake.net") + "/v2/history?codes=551&limit=1", outside);
		if (answer.items().empty()) return std::nullopt;
		const Json& quake = answer.items().front().at("earthquake");
		const std::optional<std::int64_t> at = parse_quake_time(quake.at("time").as_string());
		if (!at || static_cast<double>(portus::now_ms() - *at) / kMsPerHour > kRecentHours) return std::nullopt;
		const double scale = quake.at("maxScale").as_number(-1);
		if (scale < min_scale) return std::nullopt;
		const Json& center = quake.at("hypocenter");
		const std::string& place = center.at("name").as_string();
		const double magnitude = center.at("magnitude").as_number(-1);
		return "🌐 地震 " + clock_text(*at) + " " + (place.empty() ? "震源不明" : place) + (magnitude >= 0 ? " M" + lapilli::js_math::js_to_fixed(magnitude, 1) : "")
			+ " 最大震度" + scale_name(scale);
	} catch (const std::exception&) {
		return std::nullopt;		//地震の一覧が取れないだけで、警報まで出なくなるのを避ける
	}
}

}

Section disaster_section(const std::string& warning_area, double min_quake_scale, const OpenData& outside) {
	Section section{ "disaster", "🚨 防災情報", {} };
	if (!warning_area.empty()) add_warnings(section, warning_area, outside);
	if (std::optional<std::string> quake = quake_line(min_quake_scale, outside)) section.lines.push_back(*std::move(quake));
	else if (warning_area.empty()) section.lines.push_back("直近" + std::to_string(kRecentHours) + "時間に震度" + scale_name(min_quake_scale) + "以上の地震はありません");
	return section;
}

}
