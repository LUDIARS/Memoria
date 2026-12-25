// Domain: http-api
//受け取る値の確かめと、失敗の返し方。Node 版が 500 や 200 で済ませていて、わざと変えた所を見る
#include <optional>
#include <string>
#include <utility>

#include "activity/event_routes.hpp"
#include "bookmarks/bulk_save.hpp"
#include "bookmarks/store.hpp"
#include "books/shelf.hpp"
#include "browsing/routes.hpp"
#include "db/json_row.hpp"
#include "db/shared_database.hpp"
#include "dictionary/routes.hpp"
#include "chain_bench.hpp"
#include "dig/routes.hpp"
#include "http/request.hpp"
#include "js/local_time.hpp"
#include "line/routes.hpp"
#include "memory_db.hpp"
#include "transit/rides.hpp"
#include "ui/api.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

db::Database opened() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

//HTTP と同じ表を通して呼ぶ。答えは「番号 本文」
std::string answer(http::Routes routes, const std::string& method, const std::string& address, const std::optional<std::string>& body = std::nullopt) {
	const ui::Api api(std::move(routes), [](const std::string&, std::string_view, int, const portus::Logger&) {});
	portus::RequestContext from;
	from.remote_addr = "127.0.0.1";
	from.headers.add("host", "localhost:5180");
	const portus::Reply reply = api.call(from, method, address, body ? std::optional(ui::ApiBody{ *body, "application/json" }) : std::nullopt);
	return std::to_string(reply.status) + " " + reply.body;
}

std::string fifty_one_urls() {
	Json urls = Json::array();
	for (int i = 0; i < 51; ++i) urls.push_back("https://a.test/" + std::to_string(i));
	return Json::object({ { "urls", std::move(urls) } }).dump();
}

}

TEST(count_queries, "件数の指定: 数でない・負・端数は 400。大きすぎる limit は 10000 で止める") {
	const auto given = [](const char* query, double (*read)(const portus::RequestContext&, std::string_view, double)) {
		http::Routes routes = { portus::RouteDef("GET", "/x", [read](portus::RequestContext& ctx) { return portus::Reply(200, std::to_string(static_cast<int>(read(ctx, "limit", 7)))); }) };
		return answer(std::move(routes), "GET", std::string("/x") + query);
	};
	CHECK_STR(given("", http::number_query), "200 7");
	CHECK_STR(given("?limit=", http::number_query), "200 7");
	CHECK_STR(given("?limit=3", http::number_query), "200 3");
	CHECK_STR(given("?limit=0", http::number_query_or), "200 7");
	CHECK_STR(given("?limit=99999999", http::number_query), "200 10000");
	CHECK_STR(given("?limit=abc", http::number_query), R"(400 {"error":"limit must be a number"})");
	CHECK_STR(given("?limit=abc", http::number_query_or), R"(400 {"error":"limit must be a number"})");
	CHECK_STR(given("?limit=-1", http::number_query), R"(400 {"error":"limit must be a non-negative integer"})");
	CHECK_STR(given("?limit=1.5", http::number_query), R"(400 {"error":"limit must be a non-negative integer"})");
}

TEST(event_times, "出来事: 時差の違う時刻を UTC に揃えて、起きた順に並べる。読めない時刻は断る") {
	db::SharedDatabase database(opened());
	const auto send = [&](const char* time) {
		return answer(activity::event_routes(database), "POST", "/api/activity/event", Json::object({ { "kind", "git_commit" }, { "ref_id", time }, { "occurred_at", time } }).dump()).substr(0, 3);
	};
	CHECK_STR(send("2026-01-02T09:30:00+09:00"), "200");
	CHECK_STR(send("2026-01-02T01:00:00Z"), "200");
	CHECK_STR(send("いつか"), "400");
	const Json items = Json::parse(answer(activity::event_routes(database), "GET", "/api/activity/events").substr(4)).at("items");
	CHECK_STR(items.items().at(0).at("occurred_at").as_string(), "2026-01-02T01:00:00.000Z");
	CHECK_STR(items.items().at(1).at("occurred_at").as_string(), "2026-01-02T00:30:00.000Z");
}

TEST(ride_days, "乗車の日: 時差の付いた時刻は、この PC の日付で数える") {
	db::Database db = opened();
	const auto add = [&](const char* from, const Json& departure) { db.prepare("INSERT INTO transit_rides (from_station, to_station, departure_at) VALUES (?, '駅', ?)").bind_all(from, departure.is_null() ? std::nullopt : std::optional(departure.as_string())).run(); };
	add("GPS", "2026-01-02T20:00:00.000Z");
	add("手入力", "2026-01-02T08:00");
	add("時刻なし", Json());
	db.prepare("UPDATE transit_rides SET recorded_at = '2026-01-02 20:00:00' WHERE departure_at IS NULL").run();
	const std::string day = testing_support::scalar_text(db, "SELECT date('2026-01-02 20:00:00', 'localtime')");
	CHECK_EQ(transit::rides_of_date(db, day).items().size(), day == "2026-01-02" ? std::size_t{ 3 } : std::size_t{ 2 });
	CHECK(transit::rides_of_date(db, "2026-01-02").dump().contains("手入力"));
}

TEST(bookmark_text_search, "ブックマークの検索: % と _ はただの文字。メモも探す") {
	db::Database db = opened();
	const auto add = [&](const char* url, const char* title, const char* memo) {
		db.prepare("INSERT INTO bookmarks (url, title, html_path, memo) VALUES (?, ?, 'x.html', ?)").bind_all(url, title, memo).run();
	};
	add("https://a.test/1", "50% 引き", "");
	add("https://a.test/2", "ふつう", "あとで a_b を読む");
	const auto found = [&](const char* text) { return bookmarks::list(db, { .category = {}, .search = text }).items().size(); };
	CHECK_EQ(found("%"), std::size_t{ 1 });
	CHECK_EQ(found("a_b"), std::size_t{ 1 });
	CHECK_EQ(found("_"), std::size_t{ 1 });
	CHECK_EQ(found("ふつう"), std::size_t{ 1 });
}

TEST(bulk_save_limit, "まとめて保存: 50 件まで。閲覧の削除は、消えた数を返す") {
	testing_support::ChainBench bench({}, {});
	db::SharedDatabase& database = bench.database;
	const browsing::RouteDeps deps{
		.database = database, .open_bookmark = [](db::Database&, const std::string&) { return std::optional<std::int64_t>(); },
		.look_up_domain = [](const std::string&) {}, .look_up_page = [](const std::string&) {},
	};
	constexpr const char* kTooMany = R"(400 {"error":"urls must be 50 or fewer"})";
	const bookmarks::HtmlFiles files(bench.dir.path());
	const http::Routes saving = bookmarks::bulk_save_routes({ database, files, {}, {} }, bench.chains);
	CHECK_STR(answer(saving, "POST", "/api/visits/bookmark", fifty_one_urls()), kTooMany);
	CHECK_STR(answer(saving, "POST", "/api/dig/1/save", fifty_one_urls()), kTooMany);

	database.with([](db::Database& db) { db.prepare("INSERT INTO page_visits (url) VALUES ('https://a.test/')").run(); });
	CHECK_STR(answer(browsing::routes(deps), "DELETE", "/api/visits", R"({"urls":["https://a.test/","https://none.test/"]})"), R"(200 {"ok":true,"removed":1})");
}

TEST(dictionary_conflicts, "辞書: ほかの用語と同じ名前や、空の名前には直せない") {
	db::SharedDatabase database(opened());
	const auto call = [&](const char* method, const char* address, const char* body) { return answer(dictionary::routes(database), method, address, body); };
	CHECK_STR(call("POST", "/api/dictionary", R"({"term":"甲"})"), R"(200 {"id":1,"existed":false})");
	CHECK_STR(call("POST", "/api/dictionary", R"({"term":"乙"})"), R"(200 {"id":2,"existed":false})");
	CHECK_STR(call("PATCH", "/api/dictionary/2", R"({"term":" 甲 "})").substr(0, 3), "409");
	CHECK_STR(call("PATCH", "/api/dictionary/2", R"({"term":" "})").substr(0, 3), "400");
	CHECK_STR(call("PATCH", "/api/dictionary/2", R"({"term":"乙","notes":"n"})").substr(0, 3), "200");
	CHECK_STR(call("POST", "/api/dictionary/2/links", R"({"source_kind":"dig","source_id":null})").substr(0, 3), "400");
}

TEST(same_isbn, "本: 同じ ISBN の本がもうあるかを、自分を除いて見る") {
	db::Database db = opened();
	const Json isbn = "9784873119038";
	const books::Book book = books::insert(db, Json::object({ { "title", "本" }, { "isbn13", isbn } }), 0);
	CHECK(books::is_isbn_taken(db, isbn, std::nullopt));
	CHECK(!books::is_isbn_taken(db, isbn, static_cast<double>(book.id)));
	CHECK(!books::is_isbn_taken(db, Json(), std::nullopt));
}

TEST(line_unreachable, "LINE の試し送り: つながらないときは 502 と理由。番地は出さない") {
	db::SharedDatabase database(opened());
	database.with([](db::Database& db) {
		db.prepare("INSERT INTO app_settings (key, value) VALUES ('features.line.channel_access_token', 'fake'), ('features.line.to', 'U1')").run();
	});
	const line::Api api{ "http://127.0.0.1:1", {} };
	const runtime::TempDir ledger_dir("memoria-test");
	chains::Ledger ledger(ledger_dir.path(), portus::Logger{});
	const std::string reply = answer(line::routes(database, [](const std::string&) { return std::optional<std::string>(); }, api, ledger), "POST", "/api/line/test", "{}");
	CHECK_STR(reply, R"(502 {"ok":false,"error":"LINE につながりませんでした","reason":"LINE につながりませんでした"})");
}
