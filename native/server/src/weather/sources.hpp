// Domain: environment-sensing
#pragma once
//予報を突き合わせる相手 (server/weather/sources/)。返事の形の違いはここで吸い取り、1 時間ごとの「雨か」だけを外へ出す
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "config.hpp"
#include "geo/distance.hpp"

namespace memoria::server::weather {

struct HourPoint {
	std::string time;		//"2026-06-09T14:00"
	bool is_rain = false;
	std::optional<double> chance = {};		//降水確率 (％)
	std::optional<double> amount_mm = {};
};

struct SourceKeys {
	std::string openweathermap;		//空なら使わない
	std::string weatherapi;
	std::string user_agent;			//MET Norway が連絡先付きで求める
};

struct SourceForecast {
	std::string source_id;
	std::optional<std::string> error = {};		//失敗した理由
	std::vector<HourPoint> points = {};
};

struct SourceInfo {
	std::string id;
	std::string label;
	bool needs_openweathermap_key = false;
	bool needs_weatherapi_key = false;
};

//相手の一覧。並びは画面に出る順
[[nodiscard]] const std::vector<SourceInfo>& all_sources();
[[nodiscard]] bool is_known_source(std::string_view id);
//鍵の要らない相手
[[nodiscard]] std::vector<std::string> default_source_ids();
[[nodiscard]] bool is_available(const SourceInfo& source, const SourceKeys& keys);

//ids のうち使える相手へ、並べて聞く。1 つが失敗しても、ほかは止めない。step の下に、相手ごとの単位を足す
[[nodiscard]] std::vector<SourceForecast> ask_sources(const geo::Point& at, const SourceKeys& keys, const std::vector<std::string>& ids, const EnvLookup& env, chains::Step& step);

}
