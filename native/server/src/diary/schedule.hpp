// Domain: memo-and-diary
#pragma once
//日記と週報を、決まった時刻に積む: 毎日 0 時に前の日の日記、日曜の 23 時にその週の週報
#include <cstdint>
#include <functional>
#include <string>

#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::diary {

//次に積む時刻 (この PC の時間帯。日付が変わりきってから動くように、5 秒過ぎ)
[[nodiscard]] std::int64_t next_midnight(std::int64_t now_ms);
[[nodiscard]] std::int64_t next_sunday_evening(std::int64_t now_ms);

struct ScheduleDeps {
	db::SharedDatabase& database;
	std::function<void(const std::string& date)> enqueue_diary;
	std::function<void(const std::string& week_start)> enqueue_weekly;
	portus::Logger log;
};

//設定 (diary_auto_generate) が切ってあれば、時刻が来ても積まない
class Schedule {
public:
	explicit Schedule(ScheduleDeps deps);

	void start();
	void stop();

private:
	void on_midnight();
	void on_sunday_evening();
	[[nodiscard]] bool is_enabled();

	ScheduleDeps deps_;
	runtime::PeriodicTask daily_;		//この 2 つは最後に置く (動いている回が上のものを使う)
	runtime::PeriodicTask weekly_;
};

}
