// Domain: feed-ingestion
#include "rss/background.hpp"

#include <algorithm>
#include <exception>
#include <string>
#include <utility>

#include "rss/feed_settings.hpp"

namespace memoria::server::rss {

namespace {

constexpr std::size_t kVisitors = 4;
constexpr std::size_t kMaxWaitingVisits = 256;
constexpr std::chrono::seconds kFirstCheck{ 45 };
constexpr std::chrono::seconds kCheckInterval{ 60 };

}

Background::Background(BackgroundDeps deps)
	: deps_(std::move(deps)), rounds_("[rss] poll", [this] { visit_if_due(); }, deps_.log), scoring_("[rss] scoring", [this] { score_requested(); }, deps_.log),
	  visits_(kVisitors, kMaxWaitingVisits) {}

void Background::visit_soon(double feed_id) {
	const auto visit = [this, feed_id] {
		if (runtime::is_stopped(deps_.stop)) return;
		try {
			(void)deps_.collector.visit(feed_id);
			score_soon(kArticlesPerScoring);
		} catch (const runtime::Stopped&) {
			//行には何も残らず、次に起動してから取り直される
		} catch (const std::exception& error) {
			deps_.log.error(std::string("[rss] initial poll failed: ") + error.what());
		}
	};
	if (!visits_.submit(visit)) deps_.log.error("[rss] too many feeds are waiting for the first poll; left one to the next round");
}

void Background::score_soon(double limit) {
	{
		const std::lock_guard lock(mutex_);
		requested_scores_ += limit;
	}
	scoring_.schedule({});
}

void Background::score_requested() {
	double limit = 0;
	{
		const std::lock_guard lock(mutex_);
		limit = std::exchange(requested_scores_, 0);
	}
	if (limit > 0) (void)deps_.collector.score_waiting(limit);
}

void Background::start() {
	rounds_.schedule({ .first_delay = kFirstCheck, .interval = kCheckInterval });
}

void Background::stop() {
	rounds_.stop();
	scoring_.stop();
}

void Background::visit_if_due() {
	const FeedSettings settings = deps_.database.with(feed_settings);
	if (!settings.is_enabled) return;
	const std::chrono::duration<double, std::ratio<60>> interval(std::max(kMinIntervalMinutes, settings.interval_minutes));
	const auto now = std::chrono::steady_clock::now();
	if (last_round_ && now - *last_round_ < interval) return;
	last_round_ = now;
	const Round round = deps_.collector.visit_all();
	if (round.added == 0 && round.notified == 0) return;
	deps_.log.info("[rss] poll: feeds=" + std::to_string(round.feeds) + " new=" + std::to_string(round.added) + " scored=" + std::to_string(round.scored)
		+ " notified=" + std::to_string(round.notified));
}

}
