// Domain: concordia-integration
//取った中身と書き方の揺れは native/parity/cases/repos.mjs で Node 版と比べる。ここは、途中で終わるときの扱い
#include "repo_watch/github_summary.hpp"
#include "repo_watch/store.hpp"

#include <thread>

#include "canned_server.hpp"
#include "chains/ledger.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;

TEST(repo_watch_interrupted, "作業一覧: 本体が終わるときは、失敗として返さずに抜ける") {
	testing_support::CannedServer silent({ "" });
	const github::ApiClient client = { .base = "http://127.0.0.1:" + std::to_string(silent.port()), .token = "", .user_agent = "test", .stop = {} };
	const runtime::TempDir dir("memoria-repo-watch-test");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	std::thread stopper([&] {
		while (silent.requests().empty()) std::this_thread::yield();
		ledger.request_stop();
	});
	bool was_stopped = false;
	try {
		(void)ledger.run_here("lane", "target", [&](chains::Step& step) { return repo_watch::fetch_summary(client, "o/r", step).columns; });
	} catch (const runtime::Stopped&) {
		was_stopped = true;
	}
	stopper.join();
	CHECK(was_stopped);
}

TEST(repo_watch_unreachable, "作業一覧: リポを読めなかったときは、理由だけを書き、前に取れた中身を残す") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	const double id = static_cast<double>(repo_watch::add(db, { .owner = "o", .name = "r" }).value_or(0));
	repo_watch::Summary known{ .is_found = true };
	known.columns.set("default_branch", "main");
	known.kinds = { "pr" };
	known.items.push_back(portus::Json::object({ { "kind", "pr" }, { "number", 1 }, { "title", "題" }, { "html_url", "u" } }));
	repo_watch::save_summary(db, id, known);

	repo_watch::Summary failed;
	failed.columns.set("fetch_error", "届かない");
	repo_watch::save_summary(db, id, failed);
	const portus::Json row = repo_watch::find(db, id);
	CHECK_STR(row.at("default_branch").as_string() + row.at("fetch_error").as_string(), "main届かない");
	CHECK(!row.at("fetched_at").is_null());
	CHECK_EQ(repo_watch::items_of(db, id, 5).items().size(), std::size_t{ 1 });

	repo_watch::save_summary(db, id, known);
	CHECK(repo_watch::find(db, id).at("fetch_error").is_null());
}
