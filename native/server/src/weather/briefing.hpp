// Domain: environment-sensing
#pragma once
//今日の雨のまとめ: 場所ごとに予報を突き合わせ、本当に雨かを決める (server/weather/briefing.ts)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "weather/deps.hpp"
#include "weather/rain_judgement.hpp"

namespace memoria::server::weather {

struct BriefingEntry {
	std::string place;
	std::string kind;		//"home" か "likely"
	RainVerdict verdict;
	int answered = 0;		//答えた相手の数
	int failed = 0;
};

struct Briefing {
	std::string date;
	std::vector<BriefingEntry> entries;
};

[[nodiscard]] Briefing build_briefing(const WeatherDeps& deps, std::int64_t now_ms);
[[nodiscard]] portus::Json to_json(const Briefing& briefing);

struct BriefingMessage {
	std::string title;
	std::string body;
};
//知らせの文。雨の場所が無ければ、notify_when_clear のときだけ「心配なし」にする
[[nodiscard]] std::optional<BriefingMessage> briefing_message(const Briefing& briefing, bool notify_when_clear);

}
