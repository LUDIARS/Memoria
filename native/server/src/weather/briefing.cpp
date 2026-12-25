// Domain: environment-sensing
#include "weather/briefing.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <utility>

#include "blackbox/decisions.hpp"
#include "chains/side_by_side.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "settings/store.hpp"
#include "weather/ensemble_runs.hpp"
#include "weather/settings.hpp"
#include "weather/targets.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

const chains::Part kEnsemble{ .name = "ensemble", .failure = "storage-failed", .effect = portus::UnitEffect::committed };
const chains::Part kJudge{ .name = "judge", .failure = "judgement-failed", .after = "ensemble", .effect = portus::UnitEffect::committed };

chains::Part part_of(const Target& target) {
	return { .name = "place", .key = target.name, .is_required = false, .failure = "storage-failed", .after = "places", .effect = portus::UnitEffect::committed };
}

bool is_rainy(const BriefingEntry& entry) {
	return entry.verdict.is_rain;
}

Json entry_json(const BriefingEntry& entry) {
	const RainVerdict& verdict = entry.verdict;
	Json out = Json::object({ { "place", entry.place }, { "kind", entry.kind } });
	if (verdict.will_rain) out.set("willRain", *verdict.will_rain);
	out.set("onsetHour", verdict.onset ? Json(verdict.onset->hour) : Json());
	out.set("votesAtOnset", verdict.onset ? Json::object({ { "rain", verdict.onset->rain_votes }, { "total", verdict.onset->total_votes } }) : Json());
	out.set("popAtOnset", verdict.onset && verdict.onset->average_chance ? Json(*verdict.onset->average_chance) : Json());
	out.set("source", blackbox::source_text(verdict.is_by_rule));
	out.set("status", blackbox::status_text(verdict.needs_review));
	out.set("rationale", verdict.rationale);
	out.set("decisionId", verdict.decision_id);
	out.set("sourcesUsed", entry.answered);
	out.set("sourcesFailed", entry.failed);
	return out;
}

std::string joined_places(const std::vector<BriefingEntry>& entries, std::string_view separator) {
	std::string out;
	for (const BriefingEntry& entry : entries) {
		if (&entry != &entries.front()) out += separator;
		out += entry.place;
	}
	return out;
}

//"7時頃"
std::string hour_label(const std::string& hour) {
	return js::to_string(js::to_number(Json(hour.substr(11, 2)))) + "時頃";
}

std::string judged_by(const RainVerdict& verdict) {
	if (!verdict.is_by_rule) return " [AI判定]";
	return verdict.needs_review ? " [ルール判定/OK・NG待ち]" : " [ルール判定]";
}

std::string rain_line(const BriefingEntry& entry) {
	const std::optional<EnsembleHour>& onset = entry.verdict.onset;
	std::string line = "[" + entry.place + "] " + (onset ? hour_label(onset->hour) : "日中") + "から雨";
	if (onset) {
		line += " (" + std::to_string(onset->rain_votes) + "/" + std::to_string(onset->total_votes) + "ソース一致";
		if (onset->average_chance) line += " / 降水確率" + js::to_string(*onset->average_chance) + "%";
		line += ")";
	}
	return line + judged_by(entry.verdict);
}

}

Briefing build_briefing(WeatherDeps deps, const BriefingPlan& plan, chains::Step& step) {
	deps.stop = step.stop();
	const double threshold = weather_settings(deps.database.with(settings::load)).agreement_threshold;
	Briefing briefing{ .date = js::local_date(plan.now_ms), .entries = {} };
	const std::vector<Target> targets = resolve_targets(deps, plan.now_ms, step);
	for (const Target& target : targets) step.plan(part_of(target));

	std::vector<std::optional<BriefingEntry>> found(targets.size());
	chains::side_by_side(targets.size(), plan.places_at_once, [&](std::size_t i) {
		const Target& target = targets[i];
		const auto check = [&](chains::Step& place) {
			place.plan(kEnsemble);
			place.plan(kJudge);
			const EnsembleRun run = place.run(kEnsemble, [&](chains::Step& unit) {
				return run_ensemble(deps, { .at = target.at, .label = target.name, .now_ms = plan.now_ms, .needs_answer = plan.needs_answer }, unit);
			});
			RainVerdict verdict = place.run(kJudge, [&](chains::Step&) {
				return judge_rain(deps, {
					.place = target.name, .date = briefing.date, .hours = hours_for_day(run.hours, briefing.date, plan.now_ms),
					.month = js::local_time(plan.now_ms).month, .agreement_threshold = threshold,
				});
			});
			found[i] = BriefingEntry{ target.name, kind_text(target), std::move(verdict), run.answered, run.failed };
			place.result(Json::object({ { "entry", without_decimals(entry_json(*found[i])) } }));
		};
		if (plan.needs_answer) (void)step.attempt(part_of(target), check);
		else step.run(part_of(target), check);
	});
	for (std::optional<BriefingEntry>& entry : found) {
		if (entry) briefing.entries.push_back(*std::move(entry));
		else ++briefing.failed_places;
	}
	if (!targets.empty() && briefing.entries.empty()) throw chains::Failure("no-source", true, "どの場所の予報も確かめられませんでした", portus::UnitEffect::unknown);
	return briefing;
}

Json to_json(const Briefing& briefing) {
	Json entries = Json::array();
	for (const BriefingEntry& entry : briefing.entries) entries.push_back(entry_json(entry));
	return Json::object({
		{ "date", briefing.date }, { "entries", std::move(entries) }, { "anyRain", std::ranges::any_of(briefing.entries, is_rainy) },
		{ "anyPending", std::ranges::any_of(briefing.entries, [](const BriefingEntry& entry) { return entry.verdict.needs_review; }) },
	});
}

std::optional<BriefingMessage> briefing_message(const Briefing& briefing, bool notify_when_clear) {
	std::vector<BriefingEntry> rainy;
	std::ranges::copy_if(briefing.entries, std::back_inserter(rainy), is_rainy);
	if (rainy.empty()) {
		if (!notify_when_clear || briefing.entries.empty()) return std::nullopt;
		return BriefingMessage{ "☀️ 今日は雨の心配なし", joined_places(briefing.entries, " / ") + " とも降水予報なし" };
	}
	std::string body;
	for (const BriefingEntry& entry : rainy) body += (body.empty() ? "" : "\n") + rain_line(entry);
	return BriefingMessage{ "☔ 今日 " + joined_places(rainy, "・") + " で雨の予報", std::move(body) };
}

}
