// Domain: environment-sensing
#pragma once
//今日の天気を調べる場所: 自宅と、その曜日に行きそうな場所 (server/weather/targets.ts)
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "geo/distance.hpp"
#include "weather/deps.hpp"

namespace memoria::server::weather {

struct Target {
	std::string name;
	geo::Point at;
	bool is_home = false;
	bool is_by_rule = false;		//行きそうな場所のとき、ルールが選んだか (そうでなければ LLM)
	std::string rationale = {};
};

inline constexpr std::size_t kMostTargets = 20;		//雨のまとめの単位が、1 つのチェーンに入る数

//多くて kMostTargets か所。step の下に places の単位を足す
[[nodiscard]] std::vector<Target> resolve_targets(const WeatherDeps& deps, std::int64_t now_ms, chains::Step& step);

[[nodiscard]] const char* kind_text(const Target& target);
[[nodiscard]] portus::Json to_json(const std::vector<Target>& targets);

}
