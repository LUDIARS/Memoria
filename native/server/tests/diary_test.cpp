// Domain: memo-and-diary
#include <cmath>
#include <filesystem>
#include <iterator>
#include <string>

#include <lapilli/fs.hpp>

#include "canned_server.hpp"
#include "db/json_row.hpp"
#include "diary/calendar.hpp"
#include "diary/entries.hpp"
#include "diary/stored_time.hpp"
#include "diary/usage_summary.hpp"
#include "github/day_commits.hpp"
#include "js/parse_float.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::string week_text(const char* date) {
	const diary::Week week = diary::week_of(date);
	return week.range.start + "|" + week.range.end + "|" + week.month + "|" + week.week_in_month.dump();
}

std::string file_text(const std::filesystem::path& path) {
	const lapilli::fs::ReadResult file = lapilli::fs::read_file(path, 1'000'000);
	return file.status == lapilli::fs::ReadStatus::ok ? file.bytes : "(none)";
}

db::Database diary_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

void add_old_row(db::Database& db, const char* date, const Json& metrics, const Json& commits) {
	db::execute(db, "INSERT INTO diary_entries (date, status, metrics_json, github_commits_json) VALUES (?, 'done', ?, ?)", { date, metrics, commits });
}

std::string reply(const std::string& status, const std::string& body) {
	return "HTTP/1.1 " + status + "\r\ncontent-length: " + std::to_string(body.size()) + "\r\nconnection: close\r\n\r\n" + body;
}

}

TEST(diary_weeks, "日記: 週の範囲と、月の何番目の月曜か") {
	CHECK_STR(week_text("2026-03-02"), "2026-03-02|2026-03-08|2026-03|1");
	CHECK_STR(week_text("2026-03-01"), "2026-02-23|2026-03-01|2026-02|4");
	CHECK_STR(week_text("2026-02-30"), "2026-03-02|2026-03-08|2026-03|1");
	CHECK_STR(week_text("2027-01-01"), "2026-12-28|2027-01-03|2026-12|4");
	CHECK_STR(week_text("2026-13-01"), "NaN-NaN-NaN|NaN-NaN-NaN|NaN-NaN|null");
	CHECK_STR(diary::month_range("2024-02").end, "2024-02-29");
	CHECK_STR(diary::month_range("2026-00").end, "2026-00-31");
}

TEST(diary_stored_time, "日記: 時差の有無が混ざった時刻") {
	const std::int64_t expected = diary::parse_stored_time("2026-03-07 01:02:03").value_or(0);
	CHECK_EQ(expected, std::int64_t{ 1'772'845'323'000 });
	for (const char* same : { "2026-03-07T01:02:03Z", "2026-03-07T01:02:03z", "2026-03-07 10:02:03+09:00", "2026-03-07T01:02:03.000Z" }) CHECK_EQ(diary::parse_stored_time(same).value_or(0), expected);
	CHECK(!diary::parse_stored_time(""));
	CHECK(!diary::parse_stored_time("さっき"));
	CHECK(!diary::local_hour("2026-03-07T01:02:03 Z"));
}

TEST(js_parse_float, "parseFloat: 先頭の数だけを読む") {
	const auto read = [](const char* text) { return js::parse_float(text).value_or(-999); };
	CHECK_EQ(read("62.5kg"), 62.5);
	CHECK_EQ(read(" 1e3x"), 1000.0);
	CHECK_EQ(read("1e+"), 1.0);
	CHECK_EQ(read("-.5e1"), -5.0);
	CHECK_EQ(read("0x10"), 0.0);
	CHECK_EQ(read("　7"), 7.0);
	CHECK_EQ(read("5."), 5.0);
	CHECK_EQ(read("1.2.3"), 1.2);
	CHECK(std::isinf(read("-Infinityx")));
	for (const char* text : { "", ".", "-", "e5", "infinity", "高い" }) CHECK(!js::parse_float(text));
}

TEST(diary_move_interrupted, "日記の移行: 途中で失敗したら DB はそのまま残り、次の回で同じ結果になる") {
	const runtime::TempDir dir("memoria-diary-test-");
	const std::filesystem::path files = dir.path() / "diary";
	const diary::Entries entries(dir.path());
	db::Database db = diary_db();
	add_old_row(db, "2026-01-01", R"({"n":1.50})", "[1]");
	add_old_row(db, "2026-01-02", R"({"n":2})", Json());
	std::filesystem::create_directories(files / "2026-01-02.json" / "in-the-way");
	CHECK_THROWS(entries.move_large_columns_to_files(db));
	CHECK_EQ(testing_support::scalar_int(db, "SELECT COUNT(*) FROM diary_entries WHERE metrics_json IS NOT NULL"), 2);
	CHECK_STR(file_text(files / "2026-01-01.json"), R"({"metrics":{"n":1.5},"github_commits":[1]})");

	std::filesystem::remove_all(files / "2026-01-02.json");
	CHECK_EQ(entries.move_large_columns_to_files(db), std::size_t{ 2 });
	CHECK_EQ(entries.move_large_columns_to_files(db), std::size_t{ 0 });
	CHECK_STR(file_text(files / "2026-01-01.json"), R"({"metrics":{"n":1.5},"github_commits":[1]})");
	CHECK_STR(file_text(files / "2026-01-02.json"), R"({"metrics":{"n":2}})");
	CHECK_EQ(std::distance(std::filesystem::directory_iterator(files), {}), 2);
	CHECK_STR(entries.find(db, "2026-01-01").at("metrics").dump(), R"({"n":1.5})");
}

TEST(diary_names, "日記: 日付の形でない行は、ファイルに触らない") {
	const runtime::TempDir dir("memoria-diary-test-");
	lapilli::fs::write_file(dir.path() / "kept.json", "{}");
	const diary::Entries entries(dir.path());
	db::Database db = diary_db();
	add_old_row(db, "../kept", R"({"n":1})", Json());
	CHECK_EQ(entries.move_large_columns_to_files(db), std::size_t{ 0 });
	entries.remove(db, "../kept");
	CHECK_STR(file_text(dir.path() / "kept.json"), "{}");
	CHECK_EQ(testing_support::scalar_int(db, "SELECT COUNT(*) FROM diary_entries"), 0);
}

TEST(diary_apps_without_input, "日記: 手を動かしていたかの列が無い DB でも、使ったアプリを数える") {
	db::Database db = diary_db();
	db.exec("INSERT INTO app_samples (sampled_at, process_name, sample_interval_sec) VALUES ('2026-03-07 12:00:00', 'code', 600), ('2026-03-07 12:10:00', 'code', 20), ('2026-03-07 12:10:00', 'x', 20)");
	CHECK_STR(diary::summarize_apps(db, "2026-03-07").dump(),
		R"({"total_minutes":10,"active_minutes":null,"by_kind":[{"kind":"unknown","minutes":10,"active_minutes":null}],"top":[{"process_name":"code","display_name":"code","kind":null,"minutes":10,"active_minutes":null}]})");
	CHECK(diary::summarize_apps(db, "2026-03-09").is_null());
}

TEST(github_day_commits, "GitHub の 1 日: リポごとに集め、読めないリポは errors に残す") {
	testing_support::CannedServer server({ reply("404 Not Found", "{}"), reply("200 OK", R"([{"sha":"0123456789","commit":{"message":"件名\n本文"}}])") });
	github::DayQuery query{ .api_base = "http://127.0.0.1:" + std::to_string(server.port()), .token = "", .user = "me", .repos = { "o/a", "o/b" }, .date = "2026-01-02", .stop = nullptr };
	Json found = github::day_commits(query);
	CHECK_STR(found.at("errors").dump(), R"(["o/a: 404 Not Found"])");
	CHECK_STR(found.at("commits").dump(), R"([{"repo":"o/b","sha":"0123456","message":"件名","author":"","created_at":"","url":""}])");
	CHECK(server.requests().at(0).starts_with("GET /repos/o/a/commits?author=me&since=2026-01-02T00%3A00%3A00Z&until=2026-01-02T23%3A59%3A59Z&per_page=100 "));

	testing_support::CannedServer search({ reply("200 OK", R"({"items":[{"sha":"a","repository":{"full_name":"o/c"}}]})"), reply("422 Unprocessable", "理由") });
	query.api_base = "http://127.0.0.1:" + std::to_string(search.port());
	query.repos.clear();
	CHECK_STR(github::day_commits(query).at("commits").items().at(0).at("repo").as_string(), "o/c");
	CHECK_STR(github::day_commits(query).dump(), R"({"error":"github API 422: 理由"})");
	CHECK(search.requests().at(0).starts_with("GET /search/commits?q=author%3Ame%20author-date%3A2026-01-02&per_page=100 "));
}
