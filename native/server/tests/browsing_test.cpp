// Domain: browsing-history
#include "browsing/page_address.hpp"
#include "browsing/suggestions.hpp"
#include "browsing/visits.hpp"

#include "db/json_row.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

TEST(page_hosts, "閲覧した URL のホスト名と、パスの最初の区切り") {
	struct Example {
		const char* url;
		const char* host;
		const char* segment;
	};
	for (const Example& example : std::initializer_list<Example>{
		{ "https://A.Test/x/y", "a.test", "x" }, { "https://a.test//x", "a.test", "x" }, { "https://a.test", "a.test", "" }, { "https://a.test/?q=/z", "a.test", "" },
		{ "chrome://settings/privacy/a", "settings", "privacy" }, { "app://Host.Name:9/docs/x", "host.name", "docs" }, { "app://u@[::1]:5/x", "[::1]", "x" },
		{ "mailto:a/b", "", "a" }, { "about:blank", "", "blank" }, { "file:///C:/docs/x", "", "C:" },
	}) {
		CHECK_STR(browsing::host_of(example.url).value_or("(none)"), example.host);
		CHECK_STR(browsing::first_path_segment(example.url), example.segment);
	}
	CHECK(!browsing::host_of("not a url"));
	CHECK(!browsing::host_of(""));
	CHECK(browsing::is_this_machine("[::1]"));
	CHECK(!browsing::is_this_machine("127.0.0.2"));
}

TEST(suggestion_order, "ブックマークし忘れの候補: 点 → 新しさ → 元の並びの逆") {
	const auto visit = [](const char* url, const char* at, int count) {
		return Json::object({ { "url", url }, { "last_seen_at", at }, { "visit_count", count } });
	};
	const Json ranked = browsing::rank_suggestions(Json::array({
		visit("https://x.test/1", "2026-01-02 00:00:00", 1), visit("https://x.test/2", "2026-01-02 00:00:00", 0), visit("https://x.test/3", "2026-01-01 00:00:00", 1),
		visit("https://saved.test/docs/b", "2025-01-01 00:00:00", 1), visit("https://saved.test/other", "2025-01-01 00:00:00", 50), visit("broken", "2026-01-01 00:00:00", 1),
	}), { "https://saved.test/docs/a", "https://saved.test/", "broken" });
	std::string order;
	for (const Json& item : ranked.items()) order += item.at("url").as_string() + "=" + Json(item.at("score")).dump() + " ";
	CHECK_STR(order, "https://saved.test/other=60 https://saved.test/docs/b=30 https://x.test/2=2 https://x.test/1=2 broken=2 https://x.test/3=2 ");
	CHECK(ranked.items()[4].at("domain").is_null());
}

TEST(visit_recording, "閲覧の記録: 回数を足し、空の題名では上書きしない") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	browsing::record(db, "https://a.test/", "題名");
	browsing::record(db, "https://a.test/", "");
	browsing::record(db, "https://a.test/", std::nullopt);
	CHECK_STR(db::select_one(db, "SELECT title, visit_count FROM page_visits").dump(), R"({"title":"題名","visit_count":3})");
	CHECK_STR(db::select_all(db, "SELECT domain, title, source FROM visit_events").dump(),
		R"([{"domain":"a.test","title":"題名","source":"browser"},{"domain":"a.test","title":"","source":"browser"},{"domain":"a.test","title":null,"source":"browser"}])");
	CHECK_EQ(browsing::count_unsaved_today(db), std::int64_t{ 1 });
}
