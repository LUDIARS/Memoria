// Domain: shopping-search
//応答は native/parity/cases/shopping.mjs、ページの読み方は native/parity/shop-samples.mjs で Node 版と比べる。ここは、重なったときと、わざと変えた所
#include "shopping/collector.hpp"

#include <string>

#include "js/date_parse.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "shopping/config_check.hpp"
#include "shopping/settings.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

Json config_with(const std::string& page_url) {
	return Json::object({
		{ "defaultsVersion", 2 }, { "enabled", true }, { "refreshHour", 7 }, { "maxItemsPerSource", 6 },
		{ "sources", Json::array({ Json::object({ { "id", "a" }, { "name", "店" }, { "kind", "sale" }, { "pageUrl", page_url }, { "searchUrlTemplate", nullptr },
			{ "shippingMode", "page" }, { "flatShippingYen", nullptr }, { "enabled", true } }) }) },
	});
}

std::int64_t at(const char* local) {
	return js::parse_date(local).value();
}

}

TEST(shopping_config_url, "買い物の設定: URL として読めなければ、理由を付けて断る") {
	CHECK_STR(shopping::check_config(config_with("x")).issues.dump(), R"([{"code":"invalid_format","format":"url","path":["sources",0,"pageUrl"],"message":"Invalid URL"}])");
	CHECK(shopping::check_config(config_with("https://a.test/")).issues.items().empty());
}

TEST(shopping_schedule, "買い物: 決めた時刻を過ぎて、今日の分がまだで、前の試みから 30 分たっていれば集める") {
	const Json config = config_with("https://a.test/");
	const std::int64_t morning = at("2026-01-02T07:00:00");
	CHECK(shopping::should_refresh(config, Json(), morning, 0));
	CHECK(!shopping::should_refresh(config, Json(), at("2026-01-02T06:59:59"), 0));
	CHECK(!shopping::should_refresh(config, Json::object({ { "date", "2026-01-02" } }), morning, 0));
	CHECK(shopping::should_refresh(config, Json::object({ { "date", "2026-01-01" } }), morning, 0));
	CHECK(!shopping::should_refresh(config, Json(), morning, morning - 29 * 60'000));
	CHECK(shopping::should_refresh(config, Json(), morning, morning - 30 * 60'000));
	Json off = config;
	off.set("enabled", false);
	CHECK(!shopping::should_refresh(off, Json(), morning, 0));
	off = config;
	off.set("sources", Json::array());
	CHECK(!shopping::should_refresh(off, Json(), morning, 0));
}

TEST(shopping_stop, "買い物: 本体が終わるときは、一覧を書かずに打ち切る。その後も次の仕事を受けられる") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	shopping::save_config(db, config_with("http://no-such-host.invalid/"));
	db::SharedDatabase database(std::move(db));
	const runtime::TempDir dir("memoria-shopping-test");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	ledger.request_stop();
	shopping::Collector collector(database, ledger);
	for (int i = 0; i < 2; ++i) {
		bool is_stopped = false;
		try {
			(void)collector.refresh();
		} catch (const runtime::Stopped&) {
			is_stopped = true;
		}
		CHECK(is_stopped);
	}
	CHECK(database.with(shopping::load_digest).is_null());
}
