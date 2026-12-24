// Domain: activity-tracking
#include "activity/samplers.hpp"

#include <exception>
#include <optional>
#include <utility>

#include "activity/app_samples.hpp"
#include "activity/sampling_settings.hpp"
#include "settings/store.hpp"

namespace memoria::server::activity {

Samplers::Samplers(SamplerDeps deps)
	: deps_(std::move(deps)), app_("[activity] app sample", [this] { sample_app(app_seconds_); }, deps_.log),
	  steam_("[activity] steam sample", deps_.sample_steam, deps_.log) {}

void Samplers::configure() {
	const SamplingPlan plan = sampling_plan(deps_.database.with(settings::load));
	app_.pause();
	steam_.pause();
	if (plan.app) {
		app_seconds_ = static_cast<int>(plan.app->count());
		app_.schedule({ .first_delay = std::chrono::milliseconds{ 0 }, .interval = *plan.app });
		deps_.log.info("[activity] app sampler started — interval " + std::to_string(plan.app->count()) + "s");
	}
	if (plan.steam) {
		steam_.schedule({ .first_delay = std::chrono::milliseconds{ 0 }, .interval = *plan.steam });
		deps_.log.info("[activity] steam sampler started — interval " + std::to_string(plan.steam->count()) + "m");
		//新しい控えが無くても、前に引けなかった名前を引き直す
		deps_.resolve_steam_names();
	}
}

void Samplers::sample_app(double interval_sec) const {
	const std::optional<ForegroundApp> app = deps_.read_foreground();
	if (!app) return;
	try {
		deps_.database.with([&](db::Database& db) { add_app_sample(db, *app, interval_sec); });
		deps_.classify(app->process_name, app->window_title ? std::vector{ *app->window_title } : std::vector<std::string>{});
	} catch (const std::exception& error) {
		deps_.log.warn(std::string("[activity] app sample insert failed: ") + error.what());
	}
}

void Samplers::stop() {
	app_.stop();
	steam_.stop();
}

}
