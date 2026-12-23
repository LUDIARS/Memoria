#pragma once
//この PC の時間帯での日付と時刻 (new Date() の getFullYear などに当たる)
#include <cstdint>
#include <string>

namespace memoria::server::js {

struct LocalTime {
	int year = 0;
	int month = 0;		//1〜12
	int day = 0;
	int hour = 0;
	int minute = 0;
	int second = 0;
	int weekday = 0;	//0 = 日曜
};

[[nodiscard]] LocalTime local_time(std::int64_t epoch_ms);

//"2026-01-02"
[[nodiscard]] std::string local_date(std::int64_t epoch_ms);

}
