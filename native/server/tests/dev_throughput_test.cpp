// Domain: dev-throughput
//集め方は native/parity/cases/dev-throughput.mjs で Node 版と比べる。ここは、日本時間の境目と、停止
#include "dev_throughput/collector.hpp"

#include <atomic>
#include <memory>
#include <string>

#include "dev_throughput/jst_day.hpp"
#include "dev_throughput/store.hpp"
#include "github/code_files.hpp"
#include "js/date_parse.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::int64_t at(const char* utc) {
	return js::parse_date(utc).value();
}

EnvLookup env_of(const char* wanted, const char* value) {
	return [wanted = std::string(wanted), value](const char* name) { return wanted == name ? std::optional<std::string>(value) : std::nullopt; };
}

}

TEST(dev_jst_days, "開発量: 1 日は日本時間の 0 時から。この PC の時間帯によらない") {
	CHECK_STR(dev_throughput::jst_day_of(at("2026-01-01T14:59:59Z")), "2026-01-01");
	CHECK_STR(dev_throughput::jst_day_of(at("2026-01-01T15:00:00Z")), "2026-01-02");
	const std::vector<std::string> days = dev_throughput::recent_jst_days(at("2026-03-01T00:00:00Z"), 3);
	CHECK(days == std::vector<std::string>({ "2026-03-01", "2026-02-28", "2026-02-27" }));
	CHECK_STR(dev_throughput::jst_day_range("2026-01-02"), "2026-01-02T00:00:00+09:00..2026-01-02T23:59:59+09:00");
}

TEST(dev_merges, "開発量: マージは、最後の更新の日にリポごとに数える。並んだ日のほかは数えない") {
	const auto counts = dev_throughput::count_merges({ { "o/a", "2026-01-01T15:00:00Z" }, { "o/b", "2026-01-02T00:00:00Z" }, { "o/a", "2026-01-02T01:00:00Z" }, { "o/a", "2025-01-01T00:00:00Z" }, { "o/a", "x" } }, { "2026-01-02", "2026-01-01" });
	CHECK_EQ(counts.at("2026-01-02").total, 3);
	CHECK_STR(counts.at("2026-01-02").by_repo.dump(), R"({"o/a":2,"o/b":1})");
	CHECK_EQ(counts.at("2026-01-01").total, 0);
}

TEST(dev_code_files, "コードのファイル: 拡張子で選び、作られたものと同梱の部品は外す") {
	for (const char* const path : { "server/index.ts", "Assets/Scripts/Player.cs", "A.CPP", "a\\b.py", "src/report.ts", "Dist/a.js" }) CHECK(github::is_code_file(path));
	for (const char* const path : { "package-lock.json", "engine/third_party/stb/stb_image.h", "web/dist/app.js", "a\\dist\\b.js", "public/x.min.JS", "A.Designer.cs", "ts", ".tsx/x", "reports/a.html" }) CHECK(!github::is_code_file(path));
}

TEST(dev_search_gap, "開発量: 検索の間は 2.5 秒。環境変数の数が読めなければ既定に戻す") {
	const auto gap = [](const char* value) { return dev_throughput::search_gap(env_of("MEMORIA_GITHUB_SEARCH_GAP_MS", value)).count(); };
	CHECK_EQ(dev_throughput::search_gap([](const char*) { return std::nullopt; }).count(), 2'500);
	CHECK_EQ(gap("5"), 5);
	CHECK_EQ(gap("-1"), 2'500);
	CHECK_EQ(gap("x"), 2'500);
	CHECK_EQ(gap("1e12"), 2'500);
}

TEST(dev_stop, "開発量: 本体が終わるときは、間を待たずに止まり、失敗の行を書かない") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db::SharedDatabase database(std::move(db));
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	const runtime::TempDir ledger_dir("memoria-test");
	chains::Ledger ledger(ledger_dir.path(), portus::Logger{});
	dev_throughput::Collector collector({ .database = database, .chains = ledger, .env = env_of("MEMORIA_GITHUB_API_BASE", "http://127.0.0.1:9"), .stop = stop, .log = {}, .search_gap = std::chrono::hours(1) });
	collector.request();
	CHECK(collector.status().at("running").as_bool());
	collector.request();		//重ねて頼んでも、もう 1 つは動かない
	*stop = true;
	ledger.request_stop();
	collector.stop();
	CHECK_EQ(database.with([](db::Database& one) { return testing_support::scalar_int(one, "SELECT count(*) FROM dev_throughput_daily"); }), 0);
}
