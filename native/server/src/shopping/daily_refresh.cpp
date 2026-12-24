// Domain: shopping-search
#include "shopping/daily_refresh.hpp"

#include <portus/util.hpp>

#include "shopping/settings.hpp"

namespace memoria::server::shopping {

using portus::Json;

DailyRefresh::DailyRefresh(db::SharedDatabase& database, Collector& collector, const portus::Logger& log)
	: database_(database), collector_(collector), task_("shopping", [this] { run(); }, log) {}

void DailyRefresh::start() {
	task_.schedule({ .first_delay = std::chrono::seconds(25), .interval = std::chrono::minutes(1) });
}

void DailyRefresh::run() {
	const std::int64_t now = portus::now_ms();
	const bool is_due = database_.with([&](db::Database& db) { return should_refresh(load_config(db), load_digest(db), now, last_attempt_ms_); });
	if (!is_due) return;
	const std::int64_t previous = last_attempt_ms_;
	last_attempt_ms_ = now;
	if (!collector_.refresh()) last_attempt_ms_ = previous;		//ほかの仕事が動いていた。次の回でもう一度見る
}

}
