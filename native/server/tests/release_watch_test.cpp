// Domain: release-watch
//応答と巡回は native/parity/cases/release-watch.mjs で Node 版と比べる。ここは、時刻の決まりと、停止と、わざと変えた所
#include "release_watch/collector.hpp"

#include <string>

#include "js/date_parse.hpp"
#include "llm/fenced_reply.hpp"
#include "memory_db.hpp"
#include "release_watch/config_check.hpp"
#include "release_watch/settings.hpp"
#include "release_watch/text.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

Json config_with(const std::string& url) {
	return Json::object({
		{ "defaultsVersion", 1 }, { "enabled", true }, { "refreshHour", 6 }, { "versionsPerSource", 5 },
		{ "sources", Json::array({ Json::object({ { "id", "a" }, { "name", "名前" }, { "kind", "rss" }, { "url", url }, { "notesUrlTemplate", nullptr }, { "includePattern", nullptr }, { "enabled", true } }) }) },
	});
}

std::int64_t at(const char* local) {
	return js::parse_date(local).value();
}

llm::Runner idle_llm() {
	return llm::Runner(llm::RunnerOptions{ .config = [] { return llm::Config{}; }, .stop = {}, .log = {} });
}

}

TEST(release_config_url, "更新の監視の設定: URL として読めなければ、理由を付けて断る") {
	CHECK_STR(release_watch::check_config(config_with("x")).issues.dump(), R"([{"code":"invalid_format","format":"url","path":["sources",0,"url"],"message":"Invalid URL"}])");
	CHECK(release_watch::check_config(config_with("https://a.test/")).issues.items().empty());
}

TEST(release_schedule, "更新の監視: 決めた時刻を過ぎて、今日の分がまだで、前の試みから 30 分たっていれば巡回する") {
	const Json config = config_with("https://a.test/");
	const std::int64_t morning = at("2026-01-02T06:00:00");
	CHECK(release_watch::should_refresh(config, Json(), morning, 0));
	CHECK(!release_watch::should_refresh(config, Json(), at("2026-01-02T05:59:59"), 0));
	CHECK(!release_watch::should_refresh(config, Json::object({ { "date", "2026-01-02" } }), morning, 0));
	CHECK(release_watch::should_refresh(config, Json::object({ { "date", nullptr } }), morning, 0));
	CHECK(!release_watch::should_refresh(config, Json(), morning, morning - 29 * 60'000));
	CHECK(release_watch::should_refresh(config, Json(), morning, morning - 30 * 60'000));
	Json off = config;
	off.set("enabled", false);
	CHECK(!release_watch::should_refresh(off, Json(), morning, 0));
	off = config;
	off.set("sources", Json::array());
	CHECK(!release_watch::should_refresh(off, Json(), morning, 0));
}

TEST(release_one_source, "更新の監視: 1 つだけの更新では日付を進めず、その日の残りの巡回を止めない") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	release_watch::save_config(db, config_with("http://127.0.0.1:9/"));
	db::SharedDatabase database(std::move(db));
	llm::Runner runner = idle_llm();
	const runtime::TempDir dir("memoria-release-test");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	release_watch::Collector collector(database, ledger, { .env = [](const char*) { return std::nullopt; }, .llm = runner, .stop = {} });
	CHECK(collector.refresh("a")->at("date").is_null());
	const Json digest = collector.refresh().value();
	CHECK(digest.at("date").is_string());
	CHECK_STR(digest.at("sources").items().front().at("error").as_string(), "URL resolves to a non-public address");
	CHECK(!collector.is_busy());
}

TEST(release_stop, "更新の監視: 本体が終わるときは、一覧を書かずに打ち切る") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	release_watch::save_config(db, config_with("http://no-such-host.invalid/"));
	db::SharedDatabase database(std::move(db));
	llm::Runner runner = idle_llm();
	const runtime::TempDir dir("memoria-release-test");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	release_watch::Collector collector(database, ledger, { .env = [](const char*) { return std::nullopt; }, .llm = runner, .stop = {} });
	ledger.request_stop();
	bool is_stopped = false;
	try {
		(void)collector.refresh();
	} catch (const runtime::Stopped&) {
		is_stopped = true;
	}
	CHECK(is_stopped);
	CHECK(!collector.is_busy());
	CHECK(database.with([](db::Database& one) { return release_watch::load_digest(one); }).is_null());
}

TEST(release_text, "更新の監視: 札を外した文と、返事の中の配列") {
	CHECK_STR(release_watch::strip_html("&lt;p&gt;一&lt;/p&gt;<li>二</li><BR / >三<br >四 &amp;lt; 1 < 2"), "一\n二\n三\n四 &lt; 1 < 2");
	CHECK_STR(release_watch::strip_html(std::string(200'000, '<')), std::string(200'000, '<'));
	CHECK_STR(llm::array_in_reply("前 [0] ```json\n[1,2]\n``` 後 [3]").dump(), "[1,2]");
	CHECK_STR(llm::array_in_reply("前 [1, [2]] 後").dump(), "[1,[2]]");
	CHECK_STR(llm::array_in_reply("[1] と [2]").dump(), "[]");
}
