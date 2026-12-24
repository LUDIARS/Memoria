// Domain: books
#include "books/weekly.hpp"

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"

namespace memoria::server::books {

namespace {

constexpr const char* kLastRunKey = "books.last_weekly_run";

std::optional<std::string> read_last_week(db::Database& db) {
	return js::string_only(db::select_one(db, "SELECT value FROM app_settings WHERE key = ?", { kLastRunKey }).at("value"));
}

void save_week(db::Database& db, const std::string& week) {
	db::execute(db, "INSERT INTO app_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value", { kLastRunKey, week });
}

}

std::string week_of(const Config& config, std::int64_t now_ms) {
	constexpr int kDaysInWeek = 7;
	return js::local_date_shifted(now_ms, -((js::local_time(now_ms).weekday - config.weekly_day + kDaysInWeek) % kDaysInWeek));
}

bool is_weekly_due(const Config& config, const std::optional<std::string>& last_week, std::int64_t now_ms, std::int64_t last_attempt_ms) {
	constexpr std::int64_t kRetryMs = std::int64_t{ 6 } * 60 * 60 * 1000;
	if (!config.is_enabled || last_week == week_of(config, now_ms)) return false;
	const js::LocalTime now = js::local_time(now_ms);
	if (now.weekday == config.weekly_day && now.hour < config.weekly_hour) return false;
	return now_ms - last_attempt_ms >= kRetryMs;
}

WeeklySchedule::WeeklySchedule(Jobs& jobs, const portus::Logger& log) : jobs_(jobs), task_("[books] weekly job", [this] { run(); }, log) {}

void WeeklySchedule::start() {
	task_.schedule({ .first_delay = std::chrono::minutes(1), .interval = std::chrono::minutes(10) });
}

void WeeklySchedule::run() {
	const std::int64_t now = portus::now_ms();
	const auto [config, week] = jobs_.database().with([](db::Database& db) { return std::pair(load_config(db), read_last_week(db)); });
	if (!is_weekly_due(config, week, now, last_attempt_ms_)) return;
	last_attempt_ms_ = now;
	if (!jobs_.run_weekly(now)) return;		//画面からの巡回が動いている
	jobs_.database().with([&, &config = config](db::Database& db) { save_week(db, week_of(config, now)); });
}

}
