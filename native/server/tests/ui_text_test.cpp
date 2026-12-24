// Domain: web-frontend
//画面で使う言い換え: タスクの期日・リポの「何時間前」・天気の絵
#include <cstdint>
#include <string>

#include <portus/json.hpp>

#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "test.hpp"
#include "ui/projects/repo_text.hpp"
#include "ui/tasks/task_due.hpp"
#include "ui/weather/weather_text.hpp"

using namespace memoria::server;
using namespace memoria::server::ui;
using portus::Json;

namespace {

//この PC の時間帯での時刻
std::int64_t local(const char* time) {
	return js::parse_date(time).value_or(0);
}

}

TEST(ui_task_due, "画面 (タスク): 日だけの期日は、時間帯が変わっても前の日にならない") {
	CHECK_STR(task_screen::due_text(""), "期日未設定");
	CHECK_STR(task_screen::due_text("2026-01-05"), "2026/1/5 (月)");
	CHECK_STR(task_screen::due_text("2026-01-05T09:03"), "2026/1/5 (月) 09:03");
	CHECK_STR(task_screen::due_text("いつか"), "いつか");
	CHECK_STR(task_screen::due_field("2026-01-05"), "2026-01-05T00:00");
	CHECK_STR(task_screen::due_field("2026-01-05T09:03:59"), "2026-01-05T09:03");
	CHECK_STR(task_screen::due_field("いつか"), "");
	CHECK_STR(task_screen::due_field(""), "");
	//UTC で書かれたものは、この PC の時間帯に直す
	CHECK_STR(task_screen::due_field(js::iso_string(static_cast<double>(local("2026-01-05T09:03")))), "2026-01-05T09:03");
}

TEST(ui_task_day, "画面 (タスク): 今日までのものと先のもの、期限切れの境目") {
	const std::int64_t now = local("2026-01-05T12:00");
	for (const char* due : { "", "いつか", "2026-01-05", "2026-01-05T23:59", "2025-12-31" }) CHECK(!task_screen::is_after_today(due, now));
	for (const char* due : { "2026-01-06", "2026-01-06T00:00" }) CHECK(task_screen::is_after_today(due, now));
	for (const char* due : { "", "いつか", "2026-01-05", "2026-01-05T12:00", "2026-01-06" }) CHECK(!task_screen::is_past(due, now));
	for (const char* due : { "2026-01-04", "2026-01-05T11:59" }) CHECK(task_screen::is_past(due, now));
	CHECK(task_screen::days_to_saturday(now) == 5);
	CHECK(task_screen::days_to_saturday(local("2026-01-10T12:00")) == 0);
	CHECK(task_screen::days_to_saturday(local("2026-01-11T12:00")) == 6);
}

TEST(ui_ago, "画面 (リポ): 「何時間前」は、切りのよい所で単位が変わる") {
	const std::int64_t now = js::parse_date("2026-01-05T00:00:00Z").value_or(0);
	const auto ago = [now](const char* time) { return project_screen::ago(Json(time), now); };
	CHECK_STR(project_screen::ago(Json(), now), "—");
	CHECK_STR(ago("昨日"), "昨日");
	CHECK_STR(ago("2026-01-04T23:59:01Z"), "たった今");
	CHECK_STR(ago("2026-01-04 23:59:00"), "1分前");
	CHECK_STR(ago("2026-01-04T23:00:00Z"), "1時間前");
	CHECK_STR(ago("2026-01-04T00:00:00Z"), "1日前");
	CHECK_STR(ago("2025-12-06T00:00:00Z"), "1ヶ月前");
	CHECK_STR(ago("2025-01-10T00:00:00Z"), "1年前");
	CHECK(ago("2026-01-06T00:00:00Z").starts_with("2026/1/"));
}

TEST(ui_ci_badge, "画面 (リポ): CI の印は、外の URL だけをリンクにする") {
	Json repo = Json::object({ { "ci_status", "completed" }, { "ci_conclusion", "failure" }, { "ci_url", "https://ci.test/1" }, { "html_url", "https://a.test/r" } });
	CHECK(project_screen::ci_badge(repo, 0).str().contains("class=\"badge bad\" href=\"https://ci.test/1\""));
	repo.set("ci_url", Json());
	CHECK(project_screen::ci_badge(repo, 0).str().contains("href=\"https://a.test/r/actions\""));
	repo.set("ci_url", "javascript:alert(1)");
	CHECK(!project_screen::ci_badge(repo, 0).str().contains("href"));
	repo.set("ci_status", "queued");
	CHECK(project_screen::ci_badge(repo, 0).str().contains("実行中"));
	repo.set("ci_status", Json());
	CHECK(project_screen::ci_badge(repo, 0).empty());
}

TEST(ui_weather_text, "画面 (天気): 番号の絵と、時刻の部分") {
	CHECK_STR(std::string(weather_screen::icon_of(Json(0))), "☀️");
	CHECK_STR(std::string(weather_screen::icon_of(Json(61))), "🌧");
	CHECK_STR(std::string(weather_screen::icon_of(Json(86))), "🌨");
	CHECK_STR(std::string(weather_screen::icon_of(Json(60))), "🌡");
	CHECK_STR(std::string(weather_screen::icon_of(Json())), "🌡");
	CHECK_STR(weather_screen::hour_text("2026-01-02T03:04:05"), "03:04");
	CHECK_STR(weather_screen::hour_text("x"), "x");
}
