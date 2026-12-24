// Domain: web-frontend
//日記の画面の、見た目でない所 (暦の並び・位置の点の分け方) と、棒のグラフ。
//分け方の期待値は、前の画面の classifyAll (server/public/src/app.ts) が出したもの
#include <cmath>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "test.hpp"
#include "ui/bar_charts.hpp"
#include "ui/diary/diary_place.hpp"
#include "ui/diary/movement.hpp"

using namespace memoria::server;
using portus::Json;
using ui::diary_screen::DiaryPlace;
using ui::diary_screen::MonthDays;
using ui::diary_screen::Movement;

namespace {

Json point(const std::string& time, double meters_north) {
	return Json::object({ { "recorded_at", time }, { "lat", 35.6595 + meters_north / 111'195 }, { "lon", 139.7 } });
}

bool is_near(double actual, double expected) {
	return std::abs(actual - expected) < 1e-6;
}

}

TEST(ui_diary_month, "日記の暦: 月の日数・1 日の曜日・となりの月・週の月曜") {
	const MonthDays march = MonthDays::of("2026-03");		//1 日は日曜
	CHECK_EQ(march.day_count, 31);
	CHECK_EQ(march.first_weekday, 0);
	CHECK_EQ(march.previous, "2026-02");
	CHECK_EQ(march.next, "2026-04");
	const std::vector<std::string> march_mondays = { "2026-02-23", "2026-03-02", "2026-03-09", "2026-03-16", "2026-03-23", "2026-03-30" };
	CHECK_EQ(march.mondays, march_mondays);
	const MonthDays june = MonthDays::of("2026-06");		//1 日は月曜
	const std::vector<std::string> june_mondays = { "2026-06-01", "2026-06-08", "2026-06-15", "2026-06-22", "2026-06-29" };
	CHECK_EQ(june.mondays, june_mondays);
	CHECK_EQ(MonthDays::of("2024-02").day_count, 29);
	CHECK_EQ(MonthDays::of("2026-01").previous, "2025-12");
	CHECK_EQ(MonthDays::of("2025-12").next, "2026-01");
}

TEST(ui_diary_place, "日記の番地: 日を開けば週は閉じる。月は、書いていなければ開いた日の月") {
	const DiaryPlace day = DiaryPlace::of_day("2026-03-07");
	CHECK_EQ(day.address(), "/ui/diary?month=2026-03&date=2026-03-07");
	CHECK_EQ(day.with_week("2026-03-02").address(), "/ui/diary?month=2026-03&week=2026-03-02");
	CHECK_EQ(day.with_month("2026-04").address(), "/ui/diary?month=2026-04&date=2026-03-07");
	CHECK_EQ(day.closed().address(), "/ui/diary?month=2026-03");
}

TEST(ui_diary_movement, "日記の移動: 速さで歩き・乗り物・停止に分ける。時刻の戻る点と読めない時刻は飛ばす") {
	const Json walk = Json::array({
		point("2026-03-07T00:00:00.000Z", 0), point("2026-03-07T01:00:00.000Z", 1), point("2026-03-07T02:00:00.000Z", 0), point("2026-03-07T02:10:00.000Z", 700),
		point("2026-03-07T02:20:00.000Z", 10'700), point("2026-03-07T03:20:00.000Z", 10'701), point("2026-03-07T04:20:00.000Z", 10'700),
	});
	const Movement moved = ui::diary_screen::movement_of(walk);
	CHECK(is_near(moved.walking_minutes, 10));
	CHECK(is_near(moved.riding_minutes, 10));
	CHECK(is_near(moved.still_minutes, 240));

	const Json odd = Json::array({ point("2026-03-07T00:10:00.000Z", 0), point("2026-03-07T00:00:00.000Z", 0), point("x", 0), point("2026-03-07T00:20:00.000Z", 0) });
	CHECK(is_near(ui::diary_screen::movement_of(odd).still_minutes, 0));
	CHECK(is_near(ui::diary_screen::movement_of(Json::array()).walking_minutes, 0));
}

TEST(ui_diary_long_walk, "日記の移動: 1 日 20 km を超えた歩きは、乗り物に数える") {
	Json points = Json::array();
	for (int at = 0; at <= 60; ++at) {
		const int minutes = at * 6;
		const std::string hour = (minutes / 60 < 10 ? "0" : "") + std::to_string(minutes / 60);
		const std::string minute = (minutes % 60 < 10 ? "0" : "") + std::to_string(minutes % 60);
		points.push_back(point("2026-03-07T" + hour + ":" + minute + ":00.000Z", at * 400));
	}
	const Movement moved = ui::diary_screen::movement_of(points);
	CHECK(is_near(moved.walking_minutes, 299.99982120367036));
	CHECK(is_near(moved.riding_minutes, 60.000178796329664));
}

TEST(ui_bar_charts, "画面: 縦棒は 1 本ごとの高さ、積み上げは合計のいちばん大きい行に合わせる。0 だけでも描ける") {
	const std::vector<std::string> hours = { "0", "1" };
	const std::vector<ui::Line> lines = { { "閲覧", { 200.0, 0.0 } }, { "活動", { 0.0, 2.0 } } };
	const std::string columns = ui::column_chart(hours, lines, " 件").str();
	CHECK(columns.contains("0 閲覧: 200 件"));
	CHECK(columns.contains("1 活動: 2 件"));
	CHECK(!columns.contains("1 閲覧"));		//0 の棒は描かない
	CHECK(!ui::column_chart(hours, std::vector<ui::Line>{ { "x", { 0.0, 0.0 } } }).str().contains("nan"));

	const std::vector<std::string> names = { "移動", "店 <1>" };
	const std::string stacked = ui::stacked_bars(names, std::vector<ui::Stack>{ { "03-07", { 30, 30 }, { "移動: 30分", "店: 30分" }, "1時間" }, { "03-08", { 0, 30 }, {}, "30分" }, { "03-09", { 0, 0 }, {}, "—" } }).str();
	CHECK(stacked.contains(R"(<rect class="c1" x="500.0" y="0" width="500.0" height="10"><title>店: 30分</title>)"));
	CHECK(stacked.contains(R"(<rect class="c1" x="0.0" y="0" width="500.0")"));
	CHECK(stacked.contains("店 &lt;1&gt;"));
	CHECK(!ui::stacked_bars(names, std::vector<ui::Stack>{ { "x", { 0, 0 }, {}, "" } }).str().contains("nan"));
}
