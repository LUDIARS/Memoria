// Domain: concordia-integration
//取った中身と書き方の揺れは native/parity/cases/repos.mjs で Node 版と比べる。ここは、途中で終わるときの扱い
#include "repo_watch/github_summary.hpp"

#include <atomic>
#include <memory>
#include <thread>

#include "canned_server.hpp"
#include "test.hpp"

using namespace memoria::server;

TEST(repo_watch_interrupted, "作業一覧: 本体が終わるときは、失敗として返さずに抜ける") {
	testing_support::CannedServer silent({ "" });
	const auto flag = std::make_shared<std::atomic<bool>>(false);
	const github::ApiClient client = { .base = "http://127.0.0.1:" + std::to_string(silent.port()), .token = "", .user_agent = "test", .stop = flag };
	std::thread stopper([&] {
		while (silent.requests().empty()) std::this_thread::yield();
		*flag = true;
	});
	bool was_stopped = false;
	try {
		(void)repo_watch::fetch_summary(client, "o/r");
	} catch (const runtime::Stopped&) {
		was_stopped = true;
	}
	stopper.join();
	CHECK(was_stopped);
}
