// Domain: concordia-integration
//リポの見張りを、チェーンで始めたときの単位と、控えに残るもの
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

#include "chain_bench.hpp"
#include "repo_watch/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

//偽の GitHub。"/repos/o/r/pulls" のような path ごとに返事を決めておく。無ければ 404
//Thread-safety: thread-safe
class FakeGithub {
public:
	void set(const std::string& path, std::string response) {
		const std::lock_guard lock(mutex_);
		answers_[path] = std::move(response);
	}
	//「枝は main、コミットが 1 つ、PR と Issue が 1 つずつ、CI は成功」のリポ
	void set_repo(const std::string& name, const std::string& title) {
		const std::string base = "/repos/o/" + name;
		const auto item = [&](int number) { return Json::object({ { "number", number }, { "title", title }, { "html_url", "u" }, { "updated_at", "2026-01-01T00:00:00Z" } }); };
		set(base, canned_json(Json::object({ { "default_branch", "main" }, { "open_issues_count", 5 } })));
		set(base + "/commits", canned_json(Json::array({ Json::object({ { "sha", "abc" }, { "commit", Json::object({ { "message", title } }) } }) })));
		set(base + "/pulls", canned_json(Json::array({ item(1) })));
		set(base + "/issues", canned_json(Json::array({ item(2) })));
		set(base + "/actions/runs", canned_json(Json::object({ { "workflow_runs", Json::array({ Json::object({ { "conclusion", "success" } }) }) } })));
	}
	[[nodiscard]] std::string answer(const std::string& request) {
		const std::string path = request.substr(4, request.find_first_of(" ?", 4) - 4);
		const std::lock_guard lock(mutex_);
		const auto found = answers_.find(path);
		return found == answers_.end() ? canned_json(Json::object({ { "message", "Not Found" } }), 404) : found->second;
	}

private:
	std::mutex mutex_;
	std::map<std::string, std::string> answers_;
};

struct Desk : ChainBench {
	Desk() : ChainBench({}, {}) {
		serve(repo_watch::routes(database, [this](const char* name) { return std::string_view(name) == "MEMORIA_GITHUB_API_BASE" ? std::optional("http://127.0.0.1:" + std::to_string(server.port())) : std::nullopt; }, stop, chains));
	}
	~Desk() {
		chains.request_stop();
		chains.join();		//仕事が server を使っている
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	void add(const std::string& name) { run("INSERT INTO repo_watch (provider, owner, name, html_url) VALUES ('github', 'o', '" + name + "', 'u')"); }

	FakeGithub github;
	CannedServer server{ [this](const std::string& request) { return github.answer(request); } };
};

}

TEST(repo_create_chain, "リポのチェーン: 登録してから中身を聞く。GitHub に無いリポでも、登録は残る") {
	Desk desk;
	desk.github.set_repo("r", "題");
	(void)desk.begin("/api/repos", R"(,"url":"https://github.com/o/r")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	const Json item = envelope.at("data").at("item");
	CHECK_STR(item.at("last_commit_message").as_string() + " " + item.at("ci_conclusion").as_string(), "題 success");
	CHECK_EQ(item.at("items").items().size(), std::size_t{ 2 });
	CHECK_STR(unit_named(envelope, "save").at("result").at("item").at("name").as_string(), "r");
	for (const char* unit : { "repo", "commit", "pulls", "issues", "ci" }) CHECK_STR(status_of(envelope, unit), "succeeded");
}

TEST(repo_missing_chain, "リポのチェーン: 見つからないリポは、登録だけが残り、理由が控えに入る") {
	Desk desk;
	(void)desk.begin("/api/repos", R"(,"url":"o/none")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "repo"), "failed: github-refused");
	CHECK(unit_named(envelope, "pulls").is_null());		//リポが読めなければ、その先は聞かない
	CHECK(desk.text("SELECT fetch_error FROM repo_watch").starts_with("GitHub API 404"));
}

TEST(repo_duplicate_chain, "リポのチェーン: 登録済みなら save が失敗する。読めない書き方は断る") {
	Desk desk;
	desk.add("r");
	CHECK_EQ(desk.begin("/api/repos", R"(,"url":"a/b/c")").status, 400);
	(void)desk.begin("/api/repos", R"(,"url":"o/r")");
	CHECK_STR(status_of(desk.finish(), "save"), "failed: duplicate");
	CHECK(desk.server.requests().empty());
}

TEST(repo_partial_refresh, "リポのチェーン: 取れなかった項目は、前の値を残す") {
	Desk desk;
	desk.add("r");
	desk.github.set_repo("r", "前");
	(void)desk.call("POST", "/api/repos/1/refresh");
	desk.github.set_repo("r", "後");
	desk.github.set("/repos/o/r/pulls", canned_json(Json::object({}), 502));
	desk.github.set("/repos/o/r/actions/runs", canned_json(Json::object({}), 403));
	(void)desk.begin("/api/repos/1/refresh");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "pulls") + " " + status_of(envelope, "ci"), "failed: github-refused failed: github-refused");
	CHECK_STR(desk.text("SELECT last_commit_message || ci_conclusion || open_pr_count FROM repo_watch"), "後success1");
	CHECK_STR(desk.text("SELECT group_concat(title, '') FROM (SELECT title FROM repo_watch_items ORDER BY kind)"), "後前");
	CHECK(desk.text("SELECT fetch_error FROM repo_watch").starts_with("pulls: GitHub API 502"));
}

TEST(repo_refresh_all_chain, "リポのチェーン: 1 つが読めなくても、ほかのリポを取り直す") {
	Desk desk;
	for (const char* name : { "none", "r" }) desk.add(name);
	desk.github.set_repo("r", "題");
	(void)desk.begin("/api/repos/refresh");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(envelope.at("data").dump(), R"({"updated":1,"failed":1})");
	CHECK_STR(desk.text("SELECT last_commit_message FROM repo_watch WHERE name = 'r'"), "題");
	CHECK_EQ(desk.call("POST", "/api/repos/refresh").status, 200);
}

TEST(repo_rate_limit_chain, "リポのチェーン: 利用の制限に当たったら、残りのリポは聞かずに失敗にする") {
	Desk desk;
	for (int i = 0; i < 12; ++i) {
		desk.add("r" + std::to_string(i));
		desk.github.set("/repos/o/r" + std::to_string(i), "HTTP/1.1 403 X\r\nx-ratelimit-remaining: 0\r\ncontent-length: 2\r\nconnection: close\r\n\r\n{}");
	}
	(void)desk.begin("/api/repos/refresh");
	const Json envelope = desk.finish();
	CHECK_EQ(envelope.at("data").at("failed").as_number(), 12);
	CHECK(desk.server.requests().size() < 12);
	CHECK_STR(desk.text("SELECT COUNT(*) FROM repo_watch WHERE fetch_error IS NULL"), std::to_string(12 - desk.server.requests().size()));
}
