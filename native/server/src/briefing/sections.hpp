// Domain: daily-briefing
#pragma once
//ブリーフィングの節 (server/briefing/sources/)。どれも材料を集めて文にするだけで、送り先は知らない。
//材料が取れなければ、失敗したと書いた節を返す。停止は runtime::Stopped
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "config.hpp"
#include "geo/distance.hpp"
#include "runtime/stop.hpp"
#include "weather/forecast.hpp"

namespace memoria::server::briefing {

struct Section {
	const char* key;
	std::string heading;
	std::vector<std::string> lines;
	bool is_failed = false;		//材料が取れず、理由の行だけになった
};

//無料で公開されている情報へ聞くためのもの
struct OpenData {
	EnvLookup env;
	runtime::StopFlag stop;
};

//遅れの出ている路線だけの一覧から、names のどれかに当たるもの
[[nodiscard]] Section train_section(const std::vector<std::string>& names, const OpenData& outside);
//これから 3 時間と、今の天気。読めない予報は std::exception
[[nodiscard]] std::vector<Section> weather_sections(const weather::Forecast& forecast, std::int64_t now_ms);
//空気の汚れと紫外線。花粉は、取れた所 (日本では出ない) だけ
[[nodiscard]] Section environment_section(const geo::Point& at, const OpenData& outside);
//articles は、直近 minutes 分に取り込んだ記事
[[nodiscard]] Section news_section(double minutes, const std::function<portus::Json()>& articles);
//tasks は、済んでいないタスク
[[nodiscard]] Section task_section(const std::function<std::vector<portus::Json>()>& tasks);
//warning_area に出ている警報と、min_quake_scale 以上の最近の地震
[[nodiscard]] Section disaster_section(const std::string& warning_area, double min_quake_scale, const OpenData& outside);

}
