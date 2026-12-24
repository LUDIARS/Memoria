// Domain: books
#pragma once
//決めた曜日の時刻を過ぎたら、その週に 1 度だけ新刊と薦める本を見直す (server/books/scheduler.ts)
#include <cstdint>
#include <optional>
#include <string>

#include <portus/log.hpp>

#include "books/book_settings.hpp"
#include "books/jobs.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::books {

//その週の始まり (巡回する曜日) の日付
[[nodiscard]] std::string week_of(const Config& config, std::int64_t now_ms);

//last_week は最後に済ませた週、last_attempt_ms は最後に試みた時刻。失敗した週は 6 時間おきにやり直す
[[nodiscard]] bool is_weekly_due(const Config& config, const std::optional<std::string>& last_week, std::int64_t now_ms, std::int64_t last_attempt_ms);

class WeeklySchedule {
public:
	WeeklySchedule(Jobs& jobs, const portus::Logger& log);

	void start();
	void stop() { task_.stop(); }

private:
	void run();

	Jobs& jobs_;
	std::int64_t last_attempt_ms_ = 0;		//run だけが触る
	runtime::PeriodicTask task_;			//上のものを使うので最後に置く
};

}
