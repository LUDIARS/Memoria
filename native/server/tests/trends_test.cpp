// Domain: usage-trends
#include "trends/day_series.hpp"
#include "trends/gps_walking.hpp"
#include "trends/keywords.hpp"
#include "trends/tally.hpp"

#include <functional>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/local_time.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::int64_t ms(std::string_view iso) {
	return portus::parse_iso8601_ms(iso).value();
}

//どの時間帯の PC でも 3 月 1 日になる時刻
const std::int64_t kFirstOfMarch = ms("2026-03-01T12:00:00Z");

std::string joined(const std::vector<std::string>& words) {
	std::string out;
	for (const std::string& word : words) out += word + "|";
	return out;
}

}

TEST(day_names, "傾向: 今日までの日の並び。小数の日数は setDate と同じに切り捨てる") {
	CHECK_STR(joined(trends::day_names(3, kFirstOfMarch)), "2026-02-27|2026-02-28|2026-03-01|");
	CHECK_STR(joined(trends::day_names(3.7, kFirstOfMarch)), "2026-02-27|2026-02-28|2026-02-28|");
	CHECK_STR(trends::day_names(33, kFirstOfMarch).front(), "2026-01-28");
	CHECK(trends::day_names(0.4, kFirstOfMarch).empty());
	CHECK(trends::day_names(-5, kFirstOfMarch).empty());
	CHECK_EQ(trends::day_names(20'000, kFirstOfMarch).size(), std::size_t{ 20'000 });
}

TEST(shifted_days, "日付のずらし: 時計の表示とミリ秒はそのまま") {
	CHECK_EQ(js::shift_local_days(js::shift_local_days(kFirstOfMarch + 250, -3), 3), kFirstOfMarch + 250);
	const js::LocalTime before = js::local_time(js::shift_local_days(kFirstOfMarch, -1));
	CHECK_EQ(before.day, 28);
	CHECK_EQ(before.hour, js::local_time(kFirstOfMarch).hour);
}

TEST(utc_text, "DB の時刻の文字列: 2 つの形と、読めないもの") {
	CHECK_EQ(js::parse_utc("2026-05-16 02:36:06").value_or(0), ms("2026-05-16T02:36:06Z"));
	CHECK_EQ(js::parse_utc("2026-05-16T02:36:06.123").value_or(0), ms("2026-05-16T02:36:06.123Z"));
	CHECK_EQ(js::parse_utc("2026-05-16").value_or(0), ms("2026-05-16T00:00:00Z"));
	CHECK(!js::parse_utc("2026-05-16T02:36:06Z"));
	CHECK(!js::parse_utc("2026-05-16T02:36:06+09:00"));
	CHECK(!js::parse_utc("いつか"));
	CHECK(!js::parse_utc(""));
}

TEST(tally_order, "数える表: 同じ数なら、先に出てきたものが上") {
	trends::Tally<double> tally;
	for (const char* name : { "b", "a", "c", "a", "c" }) tally[name] += 1;
	std::string order;
	for (const auto& [name, count] : tally.top(5, std::greater<>())) order += name;
	CHECK_STR(order, "acb");
	CHECK_EQ(tally.top(1, std::greater<>()).size(), std::size_t{ 1 });
}

TEST(words_in_titles, "言葉の切り出し: 英数字は 3 文字、かなと漢字は 2 文字から") {
	CHECK_STR(joined(trends::words_in("The Rust-Lang C++23 a-b 1abc ab _foo_bar について 日本語の題名 記事 あ")), "rust-lang|c++23|a-b|abc|foo_bar|日本語の題名|");
	CHECK_STR(joined(trends::words_in("\u212Aelvin \u0130stanbul Ünïcode 😀絵文字😀")), "kelvin|stanbul|code|絵文字|");
	CHECK_STR(joined(trends::words_in("ab")), "");
	CHECK_STR(joined(trends::words_in("")), "");
	CHECK_STR(trends::keywords({ "abc abc", "ABC", "xyz" }).dump(), R"([{"word":"abc","count":2},{"word":"xyz","count":1}])");
}

TEST(gps_day, "歩いた距離: 徒歩・乗り物・滞在を分け、ぼやけた点と長い空きは使わない") {
	const std::vector<trends::Place> places = {
		{ "自宅", { 35.0, 139.0 }, 100, true }, { "喫茶店", { 35.01, 139.0 }, 100, false }, { "", { 35.02, 139.0 }, 100, false },
	};
	const auto fix = [](const char* time, double latitude, std::optional<double> accuracy = std::nullopt) {
		return trends::GpsFix{ time, { latitude, 139.0 }, accuracy };
	};
	const std::vector<trends::GpsFix> fixes = {
		fix("2026-03-01 12:00:00", 35.0), fix("2026-03-01T12:20:00.000Z", 35.0),		//自宅に 20 分
		fix("2026-03-01 12:21:00", 35.001), fix("2026-03-01 12:22:00", 35.01),			//歩く 1 分 (111 m)、乗り物 1 分 (1001 m)
		fix("2026-03-01 12:52:00", 35.02), fix("2026-03-01 12:53:00", 35.5, 800),		//喫茶店に 30 分、ぼやけた点
		fix("2026-03-01 12:54:00", 35.02), fix("こわれた時刻", 35.02), fix("2026-03-01 13:04:00", 35.02), fix("2026-03-01 13:14:00", 35.02),		//名前の無い場所に 10 分
	};
	const Json day = trends::gps_walking(fixes, places, 1, ms("2026-03-01T13:30:00Z")).items().front();
	//日付の境目に当たらない時間帯でだけ、全部が同じ日に入る
	if (js::local_time(ms("2026-03-01T12:00:00Z")).day != js::local_time(ms("2026-03-01T13:30:00Z")).day) return;
	CHECK_STR(day.dump(), R"({"date":"2026-03-01","distance_km":1.11,"walking_distance_km":0.11,"walking_minutes":1,"travel_minutes":2,"home_minutes":20,"away_minutes":42,"away_moving_minutes":2,"away_places":[{"name":"喫茶店","minutes":30}],"away_unknown_minutes":10})");
}
