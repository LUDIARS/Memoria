// Domain: clever-search
//応答と控えの行は native/parity/cases/clever-search.mjs で Node 版と比べる。ここは、乱数で選ぶ代表と、抜き書きの切れ目
#include "clever_search/report.hpp"

#include "clever_search/query.hpp"
#include "clever_search/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::vector<Json> hits_of(int count) {
	std::vector<Json> hits;
	for (int i = 0; i < count; ++i) {
		hits.push_back(Json::object({
			{ "source_type", "activity" }, { "source_id", std::to_string(i) }, { "report_category", "development" }, { "title", "t" }, { "content", "c" },
			{ "occurred_at", "2026-01-01 00:00:00" }, { "source_subtype", nullptr }, { "score", 0 },
		}));
	}
	return hits;
}

std::string representatives(int count, std::function<std::size_t(std::size_t)> pick) {
	const Json report = clever_search::build_report("t", "t", hits_of(count), { .now_ms = 0, .elapsed_ms = 1.5, .pick = std::move(pick) });
	std::string out;
	for (const Json& citation : report.at("categories").items().front().at("representatives").items()) out += citation.at("sourceId").as_string();
	return out;
}

}

TEST(clever_representatives, "横断検索の代表: 5 件まではそのまま、超えたら、引いた番号の所を入れ替える") {
	CHECK_STR(representatives(4, [](std::size_t) { return std::size_t{ 0 }; }), "0123");
	CHECK_STR(representatives(7, [](std::size_t count) { return count - 1; }), "01234");
	CHECK_STR(representatives(7, [](std::size_t count) { return count == 6 ? std::size_t{ 1 } : std::size_t{ 4 }; }), "05236");
}

TEST(clever_excerpt, "横断検索の抜き書き: 前後 110 文字。絵文字の途中で切れたら、JS と同じ形で片割れを書く") {
	const std::string filler(109, 'x');
	const std::string excerpt = clever_search::excerpt_of("", "😀" + filler + "量子" + filler + "😀", "量子");
	CHECK_STR(Json(excerpt).dump(), "\"…\\ude00" + filler + "量子" + filler + "\\ud83d…\"");
	CHECK_STR(clever_search::excerpt_of("", "  ", "x"), "(本文なし)");
}

TEST(clever_tasks, "横断検索のタスク: 題名と中身を合わせて、全部の言葉を含むものだけ") {
	const Json task = Json::object({ { "id", 5 }, { "title", "ＭＥＭＯＲＩＡ" }, { "details", nullptr }, { "category", "学習" }, { "status", "todo" }, { "creator_type", "ai" }, { "created_at", "2026-01-01" }, { "updated_at", nullptr } });
	CHECK_EQ(clever_search::matching_tasks({ task }, "memoria 学習 todo").size(), std::size_t{ 1 });
	CHECK(clever_search::matching_tasks({ task }, "memoria doing").empty());
	CHECK_STR(clever_search::matching_tasks({ task }, "学習").front().at("occurred_at").as_string(), "2026-01-01");
}
