// Domain: environment-sensing
#include "weather/rain_judgement.hpp"

#include <algorithm>
#include <cstddef>

#include <lapilli/js_math.hpp>

#include "js/coerce.hpp"
#include "weather/llm_judgement.hpp"

namespace memoria::server::weather {

using lapilli::js_math::js_round;
using portus::Json;

namespace {

constexpr std::size_t kHoursInPrompt = 18;
constexpr double kLikelyAgreement = 0.5;		//LLM の返事が無いときの分かれ目
constexpr double kAnySource = 0.01;

std::string hour_lines(const std::vector<EnsembleHour>& hours) {
	std::string out;
	for (std::size_t at = 0; at < std::min(hours.size(), kHoursInPrompt); ++at) {
		const EnsembleHour& hour = hours[at];
		if (at > 0) out += '\n';
		out += hour.hour.substr(11) + " 雨" + std::to_string(hour.rain_votes) + "/" + std::to_string(hour.total_votes) + " (一致" + js::to_string(js_round(hour.agreement * 100))
			+ "%, pop " + (hour.average_chance ? js::to_string(*hour.average_chance) : "-") + "%, " + js::to_string(hour.max_amount_mm.value_or(0)) + "mm)";
	}
	return out;
}

std::string prompt_of(const RainQuestion& question, const Json& features) {
	return "あなたは天気予報を複数ソースで検証するアシスタントです。\n"
		"場所「" + question.place + "」の" + question.date + "について、 複数の独立した予報サイトを時刻別に突き合わせた結果です。\n\n"
		"時刻別アンサンブル (雨と言ったソース数/全ソース数):\n" + hour_lines(question.hours) + "\n\n"
		"特徴量: " + features.dump() + R"text(

「今日この場所で本当に雨が降るか」 を、 単一サイトの予報ではなく一致度で判定してください。
さらに、 この判定が単純な閾値ルールで再現できるなら proposedRule に Condition を書いてください
(feature 名: peakAgreement, peakPop, maxPrecipMm, sources, month)。

次の JSON だけを返してください:
{"willRain": true/false, "confidence": 0.0-1.0, "rationale": "理由(日本語)",
 "proposedRule": {"description":"...","when":{"op":"cmp","feature":"peakAgreement","cmp":">=","value":0.6},"output":{"willRain":true},"confidence":0.8}}
proposedRule は自信が無ければ省略可。)text";
}

Json output_of(bool will_rain) {
	return Json::object({ { "willRain", will_rain } });
}

std::optional<Json> read_output(const Json& reply) {
	const Json& will_rain = reply.at("willRain");
	if (!will_rain.is_bool()) return std::nullopt;
	return output_of(will_rain.as_bool());
}

}

Json rain_features(const std::vector<EnsembleHour>& hours, int month) {
	double agreement = 0;
	double chance = 0;
	double amount_mm = 0;
	int sources = 0;
	for (const EnsembleHour& hour : hours) {
		agreement = std::max(agreement, hour.agreement);
		chance = std::max(chance, hour.average_chance.value_or(0));
		amount_mm = std::max(amount_mm, hour.max_amount_mm.value_or(0));
		sources = std::max(sources, hour.total_votes);
	}
	return Json::object({
		{ "peakAgreement", js_round(agreement * 100) / 100 }, { "peakPop", js_round(chance) }, { "maxPrecipMm", js_round(amount_mm * 10) / 10 },
		{ "sources", sources }, { "month", month },
	});
}

RainVerdict judge_rain(const WeatherDeps& deps, const RainQuestion& question) {
	const Json features = rain_features(question.hours, question.month);
	const Json input = Json::object({ { "place", question.place }, { "date", question.date }, { "hours", to_json(question.hours) } });
	const blackbox::Decision decision = deps.engine.decide({ kWillRainDomain, input, features }, [&] {
		return ask_judgement(deps.llm, {
			.task = llm::Task::weather_rain_verify, .prompt = prompt_of(question, features),
			.fallback = {
				.output = output_of(features.at("peakAgreement").as_number() >= kLikelyAgreement), .confidence = 0.5,
				.rationale = "LLM 応答が得られず一致率で暫定判定",
			},
			.read_output = read_output, .stop = deps.stop,
		});
	});

	RainVerdict verdict{ .will_rain = {}, .is_rain = js::truthy(js::property(decision.output, "willRain")), .onset = {},
		.is_by_rule = decision.is_by_rule, .needs_review = decision.needs_review, .rationale = decision.rationale, .decision_id = decision.id };
	if (const Json* will_rain = decision.output.find("willRain")) verdict.will_rain = *will_rain;
	if (verdict.is_rain) {
		const EnsembleHour* onset = rain_onset(question.hours, question.agreement_threshold);
		if (!onset) onset = rain_onset(question.hours, kAnySource);
		if (onset) verdict.onset = *onset;
	}
	return verdict;
}

}
