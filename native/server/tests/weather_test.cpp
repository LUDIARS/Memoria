// Domain: environment-sensing
//予報の読み方・突き合わせ・応答は native/parity/cases/weather.mjs で Node 版と比べる。ここは、決まった時刻にしか動かないものと、知らせの文
#include <stdexcept>
#include <string>

#include "js/date_parse.hpp"
#include "settings/store.hpp"
#include "test.hpp"
#include "weather/briefing.hpp"
#include "weather/morning_briefing.hpp"
#include "weather/provider.hpp"
#include "weather/rain_alert.hpp"
#include "weather/source_answers.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::int64_t at(const char* local) {
	return js::parse_date(local).value();
}

weather::BriefingEntry rainy(const char* place) {
	weather::RainVerdict verdict;
	verdict.is_rain = true;
	verdict.onset = weather::EnsembleHour{ .hour = "2026-06-09T07:00", .rain_votes = 3, .total_votes = 5, .average_chance = 60 };
	return { place, "home", verdict, 5, 0 };
}

weather::Forecast forecast_of(const char* current, const char* hourly) {
	return { .at = {}, .timezone = "auto", .current = Json::parse(current), .hourly = Json::parse(hourly), .daily = Json::object() };
}

}

//期待値は Node 版の formatBriefingPush の出力
TEST(weather_briefing_message, "雨のまとめ: 知らせの文") {
	const weather::BriefingMessage one = weather::briefing_message({ "2026-06-09", { rainy("自宅") } }, false).value();
	CHECK_STR(one.title, "☔ 今日 自宅 で雨の予報");
	CHECK_STR(one.body, "[自宅] 7時頃から雨 (3/5ソース一致 / 降水確率60%) [AI判定]");

	weather::BriefingEntry unknown = rainy("海");
	unknown.verdict.onset.reset();
	unknown.verdict.is_by_rule = true;
	weather::BriefingEntry trusted = rainy("山");
	trusted.verdict.is_by_rule = true;
	trusted.verdict.needs_review = false;
	trusted.verdict.onset->hour = "2026-06-09T18:00";
	trusted.verdict.onset->average_chance = 0;
	weather::BriefingEntry clear = rainy("学校");
	clear.verdict.is_rain = false;
	weather::BriefingEntry first = rainy("自宅");
	first.verdict.onset->average_chance.reset();
	const weather::BriefingMessage many = weather::briefing_message({ "2026-06-09", { first, clear, unknown, trusted } }, false).value();
	CHECK_STR(many.title, "☔ 今日 自宅・海・山 で雨の予報");
	CHECK_STR(many.body, "[自宅] 7時頃から雨 (3/5ソース一致) [AI判定]\n[海] 日中から雨 [ルール判定/OK・NG待ち]\n[山] 18時頃から雨 (3/5ソース一致 / 降水確率0%) [ルール判定]");

	CHECK(!weather::briefing_message({ "2026-06-09", { clear } }, false));
	CHECK_STR(weather::briefing_message({ "2026-06-09", { clear, clear } }, true)->body, "学校 / 学校 とも降水予報なし");
}

TEST(weather_briefing_time, "雨のまとめ: 設定した時の 0 分だけ、1 日 1 回") {
	const auto due = [](std::map<std::string, std::string, std::less<>> values, const char* now) { return weather::is_briefing_due(settings::Values(std::move(values)), at(now)); };
	CHECK(due({}, "2026-06-09T07:00:59"));
	CHECK(!due({}, "2026-06-09T07:01:00"));
	CHECK(!due({}, "2026-06-09T06:00:00"));
	CHECK(due({ { "weather.morning_briefing.hour", "21" } }, "2026-06-09T21:00:00"));
	CHECK(!due({ { "weather.morning_briefing.enabled", "false" } }, "2026-06-09T07:00:00"));
	CHECK(!due({ { "features.weather.enabled", "0" } }, "2026-06-09T07:00:00"));
	CHECK(!due({ { "weather.morning_briefing.last_sent_date", "2026-06-09" } }, "2026-06-09T07:00:00"));
	CHECK(due({ { "weather.morning_briefing.last_sent_date", "2026-06-08" } }, "2026-06-09T07:00:00"));
}

TEST(weather_rain_notice, "雨の知らせ: 降っているか、6 時間以内に降り始めるとき") {
	const std::int64_t now = at("2026-06-09T09:10:00");
	const char* later = R"({"time":["2026-06-09T09:00","2026-06-09T12:00"],"weather_code":[0,80],"precipitation":[0,0],"precipitation_probability":[10,70]})";
	const push::Notice raining = weather::rain_notice(forecast_of(R"({"weather_code":61,"precipitation":1.25})", later), "2026-06-09", now).value();
	CHECK_STR(raining.title, "🌧 雨が降っています");
	CHECK_STR(raining.body, "雨 (降水 1.3mm) — 外出時は傘を");
	CHECK_STR(raining.tag, "memoria-weather-rain-2026-06-09");
	const push::Notice soon = weather::rain_notice(forecast_of("null", later), "2026-06-09", now).value();
	CHECK_STR(soon.title, "🌧 12:00 頃からにわか雨");
	CHECK_STR(soon.body, "今日この後にわか雨の予報 (降水確率 70%) — 出発前に傘の用意を");
	CHECK(!weather::rain_notice(forecast_of("null", later), "2026-06-09", at("2026-06-09T05:59:00")));
	CHECK_THROWS((void)weather::rain_notice(forecast_of(R"({"weather_code":61})", later), "2026-06-09", now));
	CHECK(weather::is_active_hour(at("2026-06-09T05:00:00")) && weather::is_active_hour(at("2026-06-09T21:59:59")));
	CHECK(!weather::is_active_hour(at("2026-06-09T04:59:59")) && !weather::is_active_hour(at("2026-06-09T22:00:00")));
}

TEST(weather_unreadable_times, "予報: 時刻の読めない点があれば、その相手の失敗にする") {
	CHECK_THROWS((void)weather::read_open_meteo(Json::parse(R"({"hourly":{"time":[5]}})")));
	CHECK_THROWS((void)weather::read_metno(Json::parse(R"({"properties":{"timeseries":[{"time":"いつか","data":{"next_1_hours":{}}}]}})")));
	CHECK_THROWS((void)weather::read_openweathermap(Json::parse(R"({"list":[{"dt":1e300}]})")));
	CHECK_THROWS((void)weather::read_weatherapi(Json::parse(R"({"forecast":{"forecastday":[{"hour":[{}]}]}})")));
	CHECK_THROWS((void)weather::read_openweathermap(Json()));
}

//期待値は Node の URLSearchParams の出力
TEST(weather_form, "予報の要求: URLSearchParams と同じ書き方") {
	CHECK_STR(weather::form_encoded({ { "q", "35.5,-139" }, { "key", "a b+!~'()*鍵&%20" } }), "q=35.5%2C-139&key=a+b%2B%21%7E%27%28%29*%E9%8D%B5%26%2520");
}
