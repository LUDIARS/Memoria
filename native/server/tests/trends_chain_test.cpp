// Domain: usage-trends
//コミットの傾向を、チェーンで聞いたときの単位と答え
#include <optional>
#include <string>
#include <string_view>

#include "chain_bench.hpp"
#include "test.hpp"
#include "trends/routes.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kPath = "/api/trends/github";

//o/ok と o/quiet は読める。ほかは 404
std::string answer(const std::string& request) {
	if (request.starts_with("GET /repos/o/ok/")) return canned_json(Json::array({ Json::object({ { "sha", "0123456789" }, { "commit", Json::object({ { "message", "件名" } }) } }) }));
	return request.starts_with("GET /repos/o/quiet/") ? canned_json(Json::array()) : canned_json(Json::object({}), 404);
}

struct Desk : ChainBench {
	Desk() : ChainBench({}, {}) {
		run("INSERT INTO app_settings (key, value) VALUES ('diary.github_user', 'me')");
		serve(trends::routes(database, [this](const char* name) { return std::string_view(name) == "MEMORIA_GITHUB_API_BASE" ? std::optional("http://127.0.0.1:" + std::to_string(github.port())) : std::nullopt; }, stop, chains));
	}
	~Desk() {
		chains.request_stop();
		chains.join();		//仕事が github を使っている
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	void watch(const std::string& name) { run("INSERT INTO repo_watch (provider, owner, name, html_url) VALUES ('github', 'o', '" + name + "', 'u')"); }

	CannedServer github{ answer };
};

}

TEST(github_trend_chain, "コミットの傾向のチェーン: 1 つのリポが読めなくても、ほかを数える。欠けた答えは覚えない") {
	Desk desk;
	for (const char* name : { "ok", "none", "quiet" }) desk.watch(name);
	(void)desk.begin(kPath, R"(,"days":7)");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	const Json data = envelope.at("data");
	CHECK_EQ(data.at("total").as_number(), 1);
	CHECK_EQ(data.at("failed").as_number(), 1);
	CHECK_EQ(envelope.at("trace").items().size(), std::size_t{ 4 });
	(void)desk.call("GET", std::string(kPath) + "?days=7");
	CHECK_EQ(desk.github.requests().size(), std::size_t{ 6 });
}

TEST(github_trend_remembered, "コミットの傾向のチェーン: 5 分の間は、今の口で聞いた答えを使う") {
	Desk desk;
	desk.watch("ok");
	(void)desk.call("GET", kPath);
	(void)desk.begin(kPath, R"(,"days":"30")");
	CHECK_EQ(desk.finish().at("data").at("total").as_number(), 1);
	CHECK_EQ(desk.github.requests().size(), std::size_t{ 1 });
}

TEST(github_trend_unavailable, "コミットの傾向のチェーン: 1 つも読めなければ失敗。リポが無ければ、設定が無いと答える") {
	Desk desk;
	desk.watch("none");
	(void)desk.begin(kPath);
	CHECK_STR(state_of(desk.finish()), "failed");
	Desk empty;
	(void)empty.begin(kPath);
	CHECK_STR(empty.finish().at("data").at("reason").as_string(), "github_not_configured");
}
