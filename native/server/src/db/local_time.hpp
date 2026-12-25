// Domain: native-foundation
#pragma once
#include <string>

namespace memoria::server::db {

//SQL の式: 時刻の列を、この PC の時間帯の "2026-01-02 08:30:00" にする。
//時差の付いた値 (…Z、…+09:00) だけを直す。付いていない値は、もう手元の時刻 (画面の datetime-local)
[[nodiscard]] inline std::string local_time_of(const std::string& column) {
	return "CASE WHEN " + column + " GLOB '*Z' OR " + column + " GLOB '*[+-][0-9][0-9]:[0-9][0-9]' THEN datetime(" + column + ", 'localtime') ELSE datetime(" + column + ") END";
}

//SQL の式: 乗車 (transit_rides) の、この PC の時間帯での時刻。recorded_at は SQLite の datetime('now') なので UTC
[[nodiscard]] inline std::string local_time_of_ride() {
	return "coalesce(" + local_time_of("departure_at") + ", datetime(recorded_at, 'localtime'))";
}

}
