// Domain: environment-sensing
#include "weather/briefing_maker.hpp"

#include <algorithm>
#include <utility>

#include <portus/util.hpp>

#include "js/local_time.hpp"
#include "weather/ensemble_runs.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

constexpr std::int64_t kReuseMs = 60 * 60'000;		//予報は 1 時間もすれば変わる
constexpr std::size_t kPlacesAtOnce = 4;

Json shown(const Briefing& briefing, std::int64_t made_at_ms, bool is_reused) {
	Json out = without_decimals(to_json(briefing));
	out.set("failedPlaces", briefing.failed_places);
	out.set("madeAt", portus::iso_time(made_at_ms));
	out.set("reused", is_reused);
	return out;
}

}

Briefing BriefingMaker::make(BriefingPlan plan) {
	plan.now_ms = portus::now_ms();
	Briefing briefing;
	(void)chains_.run_here(kBriefingLane, kBriefingTarget, [&](chains::Step& step) {
		briefing = remember(plan.now_ms, build_briefing(deps_, plan, step)).briefing;
		return shown(briefing, plan.now_ms, false);
	});
	return briefing;
}

void BriefingMaker::start(bool is_forced, const chains::WorkPtr& work) {
	chains_.run_in_background(work, [this, is_forced](chains::Step& step) {
		if (const std::optional<Made> made = is_forced ? std::nullopt : recent()) return shown(made->briefing, made->at_ms, true);
		const std::int64_t now = portus::now_ms();
		const Made made = remember(now, build_briefing(deps_, { .now_ms = now, .places_at_once = kPlacesAtOnce, .needs_answer = true }, step));
		return shown(made.briefing, made.at_ms, false);
	});
}

std::optional<BriefingMaker::Made> BriefingMaker::recent() {
	const std::int64_t now = portus::now_ms();
	const std::lock_guard lock(mutex_);
	if (!last_ || now - last_->at_ms >= kReuseMs || last_->briefing.date != js::local_date(now)) return std::nullopt;
	return last_;
}

BriefingMaker::Made BriefingMaker::remember(std::int64_t at_ms, Briefing briefing) {
	const bool is_whole = briefing.failed_places == 0 && std::ranges::all_of(briefing.entries, [](const BriefingEntry& entry) { return entry.answered > 0; });
	Made made{ at_ms, std::move(briefing) };
	if (is_whole) {
		const std::lock_guard lock(mutex_);
		last_ = made;
	}
	return made;
}

}
