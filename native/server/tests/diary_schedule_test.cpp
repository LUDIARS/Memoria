// Domain: memo-and-diary
#include "diary/schedule.hpp"

#include <string>

#include "diary/weather_section.hpp"
#include "diary/work_content.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

//この PC の時間帯での時刻
std::int64_t local(const char* text) {
	return js::parse_date(text).value();
}

std::string wall_text(std::int64_t time) {
	const js::LocalTime at = js::local_time(time);
	return js::local_date(time) + " " + std::to_string(at.hour) + ":" + std::to_string(at.minute) + ":" + std::to_string(at.second);
}

}

TEST(diary_next_midnight, "日記の予定: 次の 0 時") {
	CHECK_STR(wall_text(diary::next_midnight(local("2026-03-07T12:00:00"))), "2026-03-08 0:0:5");
	CHECK_STR(wall_text(diary::next_midnight(local("2026-12-31T23:59:59"))), "2027-01-01 0:0:5");
	CHECK_STR(wall_text(diary::next_midnight(local("2026-03-08T00:00:05"))), "2026-03-09 0:0:5");
}

TEST(diary_next_sunday, "週報の予定: 次の日曜の 23 時") {
	CHECK_STR(wall_text(diary::next_sunday_evening(local("2026-03-02T00:00:00"))), "2026-03-08 23:0:5");
	CHECK_STR(wall_text(diary::next_sunday_evening(local("2026-03-08T22:59:59"))), "2026-03-08 23:0:5");
	CHECK_STR(wall_text(diary::next_sunday_evening(local("2026-03-08T23:00:05"))), "2026-03-15 23:0:5");
	CHECK_STR(wall_text(diary::next_sunday_evening(local("2026-03-08T23:30:00"))), "2026-03-15 23:0:5");
}

TEST(diary_work_reply, "作業内容の返事: 最後の WORK_MINUTES の行を外す") {
	const auto read = [](const char* reply) {
		const diary::WorkContent work = diary::read_work_content(reply);
		return work.content + "|" + (work.minutes ? std::to_string(static_cast<int>(*work.minutes)) : "none");
	};
	CHECK_STR(read("本文\n\nWORK_MINUTES: 360"), "本文|360");
	CHECK_STR(read(" 本文 \n work minutes ：\t45 \t\n\n"), "本文|45");
	CHECK_STR(read("本文\nWORK_MINUTES: 1441"), "本文|none");
	CHECK_STR(read("WORK_MINUTES: 1\n間\r\nWORK_MINUTES: 2\r\n後ろ"), "WORK_MINUTES: 1\n間|2");
	CHECK_STR(read("本文 WORK_MINUTES: 5"), "本文 WORK_MINUTES: 5|none");
	CHECK_STR(read(""), "|none");
}

TEST(diary_weather_broken, "天気の節: 無ければ空、読めない予報は失敗") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	CHECK_STR(diary::weather_section(db, "2026-03-07"), "");
	db.exec("INSERT INTO weather_snapshots (fetched_at, date, lat, lon, daily_json) VALUES (1, '2026-03-07', 0, 0, '{broken'), (1, '2026-03-08', 0, 0, NULL)");
	CHECK_THROWS(diary::weather_section(db, "2026-03-07"));
	CHECK_STR(diary::weather_section(db, "2026-03-08"), "");
}
