// Domain: environment-sensing
#pragma once
//今日の雨のまとめ: 場所ごとに予報を突き合わせ、本当に雨かを決める (server/weather/briefing.ts)
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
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
	std::size_t failed_places = 0;
};

struct BriefingPlan {
	std::int64_t now_ms = 0;
	std::size_t places_at_once = 1;
	bool needs_answer = false;		//どの予報も取れない場所を、判断せずに失敗にし、ほかの場所へ進む。偽なら、最初の失敗で全体をやめる
};
//step の下に、場所を決める単位と、場所ごとの単位を足す。失敗した場所は entries に入れない。全部が失敗すれば chains::Failure
[[nodiscard]] Briefing build_briefing(WeatherDeps deps, const BriefingPlan& plan, chains::Step& step);
[[nodiscard]] portus::Json to_json(const Briefing& briefing);

struct BriefingMessage {
	std::string title;
	std::string body;
};
//知らせの文。雨の場所が無ければ、notify_when_clear のときだけ「心配なし」にする。1 か所も確かめていなければ、何も言わない
[[nodiscard]] std::optional<BriefingMessage> briefing_message(const Briefing& briefing, bool notify_when_clear);

}
