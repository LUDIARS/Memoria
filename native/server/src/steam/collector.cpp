// Domain: activity-tracking
#include "steam/collector.hpp"

#include <chrono>
#include <exception>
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
constexpr std::chrono::milliseconds kBetweenNames{ 600 };		//ストアを叩き続けない

}

Collector::Collector(CollectorDeps deps)
	: deps_(std::move(deps)), resolver_("[activity] steam app resolve", [this] { (void)resolve_names(); }, deps_.log) {}

Collector::Sample Collector::read_games() const {
	const settings::Values values = deps_.database.with(settings::load);
	const Account account{
		.api_key = std::string(portus::ecma_trim(values.text("steam.web_api_key"))),
		.steam_id = std::string(portus::ecma_trim(values.text("steam.steam_id"))),
	};
	std::optional<std::string> api_error;
	if (!account.api_key.empty() && !account.steam_id.empty()) {
		PlayedGames played = recently_played(api_bases(deps_.env).web_api, account, deps_.stop);
		if (!played.error) return { "api", std::move(played) };
		api_error = std::move(played.error);
	}
	PlayedGames played = played_on_this_machine(find_steam_dir(deps_.env));
	if (!played.error) return { "vdf", std::move(played), std::move(api_error) };
	if (api_error) played.error = std::move(api_error);
	return { "none", std::move(played) };
}

Json Collector::sample() {
	const Sample taken = read_games();
	const std::vector<PlayedGame>& games = taken.played.games;
	Json result = Json::object({ { "source", taken.source }, { "count", games.size() } });
	if (taken.played.error) {
		deps_.log.debug("[activity] steam sample skipped: " + *taken.played.error);
		result.set("error", *taken.played.error);
	}
	if (taken.api_error) result.set("apiError", *taken.api_error);
	if (games.empty()) return result;
	try {
		deps_.database.with([&](db::Database& db) { add_snapshot(db, games); });
	} catch (const std::exception& error) {
		deps_.log.warn(std::string("[activity] steam snapshot insert failed: ") + error.what());
		result.set("count", 0);
		result.set("error", "記録を書けませんでした");
	}
	resolve_names_in_background();
	return result;
}

void Collector::resolve_names_in_background() {
	resolver_.schedule({});
}

Json Collector::resolve_names() {
	const std::vector<double> appids = deps_.database.with([](db::Database& db) { return unresolved_appids(db, kMaxNamesAtOnce); });
	const std::string store = api_bases(deps_.env).store;
	int resolved = 0;
	int missing = 0;
	int errors = 0;
	for (const double appid : appids) {
		if (resolved + missing + errors > 0) runtime::wait_for(kBetweenNames, deps_.stop);
		const StoreAnswer answer = store_app(store, appid, deps_.stop);
		if (answer.error) {
			++errors;
			deps_.log.debug("[activity] steam appdetails " + js::to_string(appid) + " error: " + *answer.error);
			continue;
		}
		deps_.database.with([&](db::Database& db) {
			if (!answer.app) return remember_missing(db, appid);
			remember_app(db, appid, *answer.app);
			deps_.register_application(db, appid, *answer.app);
		});
		++(answer.app ? resolved : missing);
	}
	if (!appids.empty()) {
		deps_.log.info("[activity] steam resolve — resolved=" + std::to_string(resolved) + " notFound=" + std::to_string(missing) + " errors=" + std::to_string(errors));
	}
	return Json::object({ { "resolved", resolved }, { "notFound", missing }, { "errors", errors } });
}

}
