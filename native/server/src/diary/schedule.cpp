// Domain: memo-and-diary
#include "diary/schedule.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include <portus/util.hpp>

#include "diary/calendar.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"

namespace memoria::server::diary {

namespace {

constexpr std::int64_t kMinDelayMs = 60'000;
constexpr int kDaysPerWeek = 7;

//その日 (今日から days 日あと) の時計の時刻
std::int64_t at_clock(std::int64_t now_ms, int days, const char* clock) {
	return js::parse_date(js::local_date_shifted(now_ms, days) + "T" + clock).value_or(now_ms);
}

runtime::PeriodicTask::Schedule once_at(std::int64_t time_ms, std::int64_t now_ms) {
	return { .first_delay = std::chrono::milliseconds(std::max(kMinDelayMs, time_ms - now_ms)), .interval = {} };
}

}

std::int64_t next_midnight(std::int64_t now_ms) {
	return at_clock(now_ms, 1, "00:00:05");
}

std::int64_t next_sunday_evening(std::int64_t now_ms) {
	constexpr const char* kEvening = "23:00:05";
	const int until_sunday = (kDaysPerWeek - js::local_time(now_ms).weekday) % kDaysPerWeek;
	const std::int64_t next = at_clock(now_ms, until_sunday, kEvening);
	return next > now_ms ? next : at_clock(now_ms, until_sunday + kDaysPerWeek, kEvening);
}

Schedule::Schedule(ScheduleDeps deps)
	: deps_(std::move(deps)), daily_("diary cron", [this] { on_midnight(); }, deps_.log), weekly_("weekly cron", [this] { on_sunday_evening(); }, deps_.log) {}

void Schedule::start() {
	const std::int64_t now = portus::now_ms();
	daily_.schedule(once_at(next_midnight(now), now));
	weekly_.schedule(once_at(next_sunday_evening(now), now));
}

void Schedule::stop() {
	daily_.stop();
	weekly_.stop();
}

bool Schedule::is_enabled() {
	return settings::feature_enabled(deps_.database.with(settings::load), "diary_auto_generate");
}

void Schedule::on_midnight() {
	//次の予定を先に入れる (この回が失敗しても、翌日はまた動く)
	const std::int64_t now = portus::now_ms();
	daily_.schedule(once_at(next_midnight(now), now));
	if (!is_enabled()) {
		deps_.log.info("[diary cron] skipped (features.diary.auto_generate=false)");
		return;
	}
	const std::string yesterday = js::local_date_shifted(now, -1);
	deps_.log.info("[diary cron] generating " + yesterday);
	deps_.enqueue_diary(yesterday);
}

void Schedule::on_sunday_evening() {
	const std::int64_t now = portus::now_ms();
	weekly_.schedule(once_at(next_sunday_evening(now), now));
	if (!is_enabled()) {
		deps_.log.info("[weekly cron] skipped (features.diary.auto_generate=false)");
		return;
	}
	const std::string week_start = week_of(js::local_date(now)).range.start;
	deps_.log.info("[weekly cron] generating week " + week_start);
	deps_.enqueue_weekly(week_start);
}

}
