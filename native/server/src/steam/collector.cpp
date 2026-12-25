// Domain: activity-tracking
#include "steam/collector.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <exception>
#include <functional>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "runtime/wait.hpp"
#include "settings/store.hpp"
#include "steam/local_library.hpp"
#include "steam/store.hpp"

namespace memoria::server::steam {

using portus::Json;

namespace {

constexpr double kMaxNamesAtOnce = 30;
constexpr std::size_t kNamesPerBatch = 10;
constexpr std::chrono::milliseconds kBetweenNames{ 600 };		//ストアを叩き続けない

const chains::Part kPlaytimes{ .name = "playtimes", .failure = "source-unavailable" };
const chains::Part kSave{ .name = "save", .failure = "storage-failed", .after = "playtimes", .effect = portus::UnitEffect::committed };

struct NameCounts {
	int resolved = 0;
	int missing = 0;
	int errors = 0;

	[[nodiscard]] Json view() const { return Json::object({ { "resolved", resolved }, { "notFound", missing }, { "errors", errors } }); }
};

chains::Part batch_part(std::size_t index) {
	return { .name = "batch", .key = std::to_string(index + 1), .is_required = false, .failure = "store-unavailable", .after = index > 0 ? "batch" : "", .effect = portus::UnitEffect::committed };
}

}

Collector::Collector(CollectorDeps deps)
	: deps_(std::move(deps)), resolver_("[activity] steam app resolve", [this] { (void)resolve_names(); }, deps_.log) {}

Collector::Sample Collector::read_games(chains::Step& step) const {
	const settings::Values values = deps_.database.with(settings::load);
	const Account account{
		.api_key = std::string(portus::ecma_trim(values.text("steam.web_api_key"))),
		.steam_id = std::string(portus::ecma_trim(values.text("steam.steam_id"))),
	};
	//失敗の理由は PlayedGames が持つ
	const auto read = [&](const chains::Part& part, const char* failure, bool is_retryable, const std::function<PlayedGames()>& ask) {
		PlayedGames played;
		(void)step.attempt(part, [&](chains::Step& unit) {
			played = ask();
			if (played.error) throw chains::Failure(failure, is_retryable, *played.error);
			unit.result(Json::object({ { "count", played.games.size() } }));
		});
		return played;
	};
	std::optional<std::string> api_error;
	const bool has_account = !account.api_key.empty() && !account.steam_id.empty();
	if (has_account) {
		PlayedGames played = read({ .name = "web-api" }, "steam-unavailable", true, [&] { return recently_played(api_bases(deps_.env).web_api, account, step.stop()); });
		if (!played.error) return { "api", std::move(played) };
		api_error = std::move(played.error);
	}
	PlayedGames played = read({ .name = "local-files", .after = has_account ? "web-api" : "" }, "steam-not-found", false, [&] { return played_on_this_machine(find_steam_dir(deps_.env)); });
	if (!played.error) return { "vdf", std::move(played), std::move(api_error) };
	if (api_error) played.error = std::move(api_error);
	return { "none", std::move(played) };
}

Json Collector::take(chains::Step& step, Json& view) {
	step.plan(kPlaytimes);
	step.plan(kSave);
	const std::vector<PlayedGame> games = step.run(kPlaytimes, [&](chains::Step& unit) {
		Sample taken = read_games(unit);
		view = Json::object({ { "source", taken.source }, { "count", taken.played.games.size() } });
		if (taken.api_error) view.set("apiError", *taken.api_error);
		if (taken.played.error) {
			deps_.log.debug("[activity] steam sample skipped: " + *taken.played.error);
			view.set("error", *taken.played.error);
			throw chains::Failure("source-unavailable", true, *taken.played.error);
		}
		unit.result(Json::object({ { "source", taken.source }, { "count", taken.played.games.size() } }));
		return std::move(taken.played.games);
	});
	Json data = Json::object({ { "source", view.at("source") }, { "count", games.size() } });
	if (games.empty()) return data;
	try {
		step.run(kSave, [&](chains::Step& unit) {
			deps_.database.with([&](db::Database& db) { add_snapshot(db, games); });
			unit.result(Json::object({ { "rows", games.size() } }));
		});
	} catch (const std::exception& error) {
		deps_.log.warn(std::string("[activity] steam snapshot insert failed: ") + error.what());
		view.set("count", 0);
		view.set("error", "記録を書けませんでした");
		resolve_names_in_background();
		throw chains::Failure("storage-failed", true, "記録を書けませんでした");
	}
	resolve_names_in_background();
	return data;
}

Json Collector::sample() {
	Json view;
	try {
		(void)deps_.chains.run_here(kSnapshotLane, kOnlyTarget, [&](chains::Step& step) { return take(step, view); });
	} catch (const chains::Failure&) {
		//理由は view にある
	}
	return view;
}

void Collector::start_sample(const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this](chains::Step& step) {
		Json view;
		return take(step, view);
	});
}

void Collector::resolve_names_in_background() {
	resolver_.schedule({});
}

Json Collector::look_up_names(chains::Step& step) {
	const std::vector<double> appids = deps_.database.with([](db::Database& db) { return unresolved_appids(db, kMaxNamesAtOnce); });
	const std::string store = api_bases(deps_.env).store;
	const auto look_up = [&](double appid, NameCounts& counts) {
		const StoreAnswer answer = store_app(store, appid, step.stop());
		if (answer.error) {
			++counts.errors;
			deps_.log.debug("[activity] steam appdetails " + js::to_string(appid) + " error: " + *answer.error);
			return;
		}
		deps_.database.with([&](db::Database& db) {
			if (!answer.app) return remember_missing(db, appid);
			remember_app(db, appid, *answer.app);
			deps_.register_application(db, appid, *answer.app);
		});
		++(answer.app ? counts.resolved : counts.missing);
	};
	NameCounts total;
	for (std::size_t first = 0; first < appids.size(); first += kNamesPerBatch) {
		const std::size_t end = std::min(first + kNamesPerBatch, appids.size());
		NameCounts counts;
		try {
			step.run(batch_part(first / kNamesPerBatch), [&](chains::Step& unit) {
				for (std::size_t i = first; i < end; ++i) {
					if (i > 0) runtime::wait_for(kBetweenNames, step.stop());
					look_up(appids[i], counts);
				}
				if (counts.resolved + counts.missing == 0) throw chains::Failure("store-unavailable", true, "ストアが答えませんでした");
				unit.result(counts.view());
			});
		} catch (const chains::Failure&) {
			//答えなかった数は counts にある
		}
		total.resolved += counts.resolved;
		total.missing += counts.missing;
		total.errors += counts.errors;
	}
	if (!appids.empty()) {
		deps_.log.info("[activity] steam resolve — resolved=" + std::to_string(total.resolved) + " notFound=" + std::to_string(total.missing) + " errors=" + std::to_string(total.errors));
	}
	return total.view();
}

Json Collector::resolve_names() {
	return deps_.chains.run_here(kNamesLane, kOnlyTarget, [this](chains::Step& step) { return look_up_names(step); });
}

void Collector::start_names(const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this](chains::Step& step) { return look_up_names(step); });
}

}
