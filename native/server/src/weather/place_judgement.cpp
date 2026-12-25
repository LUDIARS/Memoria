// Domain: environment-sensing
#include "weather/place_judgement.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

#include "js/coerce.hpp"
#include "weather/llm_judgement.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

constexpr const char* kWeekdays[] = { "日", "月", "火", "水", "木", "金", "土" };

const VisitedPlace* most_visited(const std::vector<VisitedPlace>& candidates) {
	const auto found = std::ranges::max_element(candidates, {}, &VisitedPlace::visits);
	return found == candidates.end() ? nullptr : &*found;
}

std::string prompt_of(const std::string& weekday, const std::vector<VisitedPlace>& candidates) {
	std::string list;
	for (const VisitedPlace& place : candidates) {
		if (!list.empty()) list += '\n';
		list += place.name + ": " + weekday + "曜の訪問 " + std::to_string(place.visits) + " 回";
	}
	return "登録済みの場所と、 曜日別の過去の訪問回数です。\n対象曜日: " + weekday + "曜\n" + (list.empty() ? "(履歴なし)" : list) + R"(

この曜日に「行く可能性が高い場所」 を 0〜3 件選んでください。 履歴が薄ければ空配列で構いません。
ルール化できるなら proposedRule に Condition を書いてください (feature: dow, topPlace, topVisits)。

次の JSON だけを返してください:
{"names": ["場所名"], "confidence": 0.0-1.0, "rationale": "理由",
 "proposedRule": {"description":"火曜は学校","when":{"op":"cmp","feature":"dow","cmp":"==","value":2},"output":{"names":["学校"]},"confidence":0.8}})";
}

Json output_of(Json names) {
	return Json::object({ { "names", std::move(names) } });
}

std::optional<Json> read_output(const Json& reply) {
	if (!reply.at("names").is_array()) return std::nullopt;
	Json names = Json::array();
	for (const Json& name : reply.at("names").items()) {
		if (name.is_string()) names.push_back(name);
	}
	return output_of(std::move(names));
}

}

PlacesVerdict judge_likely_places(const WeatherDeps& deps, int weekday, const std::vector<VisitedPlace>& candidates) {
	const std::string weekday_name = kWeekdays[weekday];
	const VisitedPlace* top = most_visited(candidates);
	const Json features = Json::object({
		{ "dow", weekday }, { "topPlace", top ? top->name : "" }, { "topVisits", top ? top->visits : 0 }, { "candidateCount", candidates.size() },
	});
	Json listed = Json::array();
	for (const VisitedPlace& place : candidates) {
		listed.push_back(Json::object({ { "name", place.name }, { "lat", place.at.latitude }, { "lon", place.at.longitude }, { "visitsThisDow", place.visits } }));
	}
	const Json input = Json::object({ { "dow", weekday }, { "dowName", weekday_name }, { "candidates", std::move(listed) } });

	const blackbox::Decision decision = deps.engine.decide({ kLikelyPlaceDomain, input, features }, [&] {
		return ask_judgement(deps.llm, {
			.task = llm::Task::weather_likely_place, .prompt = prompt_of(weekday_name, candidates),
			.fallback = {
				.output = output_of(top && top->visits > 0 ? Json::array({ top->name }) : Json::array()), .confidence = 0.4,
				.rationale = "LLM 応答なし、 最多訪問地で暫定",
			},
			.read_output = read_output, .stop = deps.stop,
		});
	});

	const Json& names = js::property(decision.output, "names");
	if (!names.is_array()) throw std::runtime_error("result.names is not iterable");		//手で書いたルールの出力の形が違う
	PlacesVerdict verdict{ .names = {}, .is_by_rule = decision.is_by_rule, .rationale = decision.rationale };
	for (const Json& name : names.items()) {
		if (name.is_string()) verdict.names.push_back(name.as_string());
	}
	return verdict;
}

}
