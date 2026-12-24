// Domain: native-foundation
#pragma once
//この PC の時間帯での日付と時刻 (new Date() の getFullYear などに当たる)
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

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

//その日から days 日ずらした日付 (setDate(getDate() + days) のあとの年月日)
[[nodiscard]] std::string local_date_shifted(std::int64_t epoch_ms, int days);
//時計の表示はそのままに、日付だけを days 日ずらした時刻
[[nodiscard]] std::int64_t shift_local_days(std::int64_t epoch_ms, int days);

//SQLite の datetime('now') の形 ("2026-01-02 03:04:05") と ISO の形が混ざった UTC の時刻。
//new Date(text.replace(' ', 'T') + 'Z') と同じ。読めなければ nullopt
[[nodiscard]] std::optional<std::int64_t> parse_utc(std::string_view text);

}
