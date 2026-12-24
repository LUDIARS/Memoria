// Domain: web-frontend
//LLM の画面の、大きな数・ドル・日本時間の書き方と、残りのグラフ
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "test.hpp"
#include "ui/llm_usage/remaining_chart.hpp"
#include "ui/llm_usage/usage_text.hpp"

using namespace memoria::server::ui::llm_screen;
using portus::Json;

TEST(ui_llm_compact, "画面 (LLM): 大きな数は 万・億・兆 にまとめる (Intl の compact と同じ丸め)") {
	CHECK_STR(compact(0), "0");
	CHECK_STR(compact(1234), "1,234");
	CHECK_STR(compact(9999), "9,999");
	CHECK_STR(compact(10'000), "1万");
	CHECK_STR(compact(12'345), "1.2万");
	CHECK_STR(compact(99'949), "10万");
	CHECK_STR(compact(1'234'567), "123.5万");
	CHECK_STR(compact(99'999'999), "1億");
	CHECK_STR(compact(1.5e15), "1500兆");
	CHECK_STR(usd(0.1234), "$0.123");
	CHECK_STR(usd(12.345), "$12.35");
	CHECK_STR(percent(Json(0.1234)), "12.3%");
	CHECK_STR(percent(Json()), "—");
}

TEST(ui_llm_jst, "画面 (LLM): 時刻の欄は、この PC の時間帯によらず日本時間") {
	CHECK_STR(jst_input(0), "1970-01-01T09:00");
	CHECK_STR(jst_day(1'772'668'800), "3/5");
	CHECK_STR(jst_clock(1'772'668'800), "09:00");
	CHECK_EQ(read_jst_input("1970-01-01T09:01").value_or(-1), 60);
	CHECK(!read_jst_input("2026-02-30T00:00"));
	CHECK(!read_jst_input("2026-01-01"));
	CHECK(!read_jst_input(""));
}

TEST(ui_llm_chart, "画面 (LLM): 記録の抜けた所で線を切り、同じ所に重なる点は飛ばす") {
	const auto point = [](double ts, Json used) { return Json::object({ { "ts", ts }, { "used", std::move(used) }, { "reset", 90 } }); };
	const std::vector<Json> points = { point(0, 0), point(0.01, 0), point(50, 50), point(60, Json()), point(100, 120) };
	const std::string drawn = remaining_chart(points, "枠", "used", "reset", { .from = 0, .to = 100 }).str();
	CHECK(drawn.contains(R"(d="M44.0,12.0 L334.0,88.0 M624.0,164.0 ")"));
	CHECK(drawn.contains("残り 0.0%"));
	CHECK(remaining_chart({}, "枠", "used", "reset", { .from = 0, .to = 0 }).str().contains("この期間の記録はありません"));
}
