// Domain: daily-briefing
//おすすめをチェーンで作ったとき。今の口は native/parity/cases/recommendation-making.mjs で Node 版と比べる
#include "chain_bench.hpp"
#include "recommendations/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kMade = R"([{"url":"https://a.test/","title":"題","why":"理由","expected_value":"値","agent_kinds":["news"],"axis":"stagnation"}])";

std::optional<std::string> nothing(const char*) {
	return std::nullopt;
}

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "recommendation_agent", "recommendation_synthesize" }) {
		serve(recommendations::routes({ database, runs, maker, nothing, chains }));
	}
	~Desk() {
		*stop = true;
		chains.request_stop();
		runs.stop();
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	recommendations::Runs runs{ database };
	recommendations::Maker maker{ { database, llm, [this] { return llm::load_config(database.with(settings::load), nothing); }, chains, runs } };
};

std::vector<std::string> replies_with(const std::string& last) {
	std::vector<std::string> out(8, chat_reply("調べた文"));
	out.push_back(last);
	return out;
}

std::size_t count_done(const Json& envelope, std::string_view name) {
	std::size_t count = 0;
	for (const Json& unit : envelope.at("trace").items()) count += unit.at("name").as_string() == name && unit.at("status").as_string() == "succeeded" ? 1 : 0;
	return count;
}

}

TEST(recommendation_chain, "おすすめのチェーン: 見方ごとの終わりが届き、できた数を返す。1 つ失敗しても残りでまとめる") {
	std::vector<std::string> replies = replies_with(chat_reply(kMade));
	replies.front() = canned_json(Json::object(), 500);
	Desk desk(std::move(replies));
	(void)desk.begin("/api/recommendations/run");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(count_done(envelope, "analyst"), std::size_t{ 7 });
	CHECK_STR(envelope.at("data").dump(), R"({"run_id":1,"result_count":1})");
	CHECK_STR(desk.text("SELECT status || result_count FROM recommendation_runs"), "done1");
	CHECK(!desk.runs.is_running());
}

TEST(recommendation_chain_join, "おすすめのチェーン: 今の口で作っているものへ相乗りし、取り消しの口で止めると superseded で終わる") {
	Desk desk(std::vector<std::string>(9, ""));
	CHECK_EQ(desk.call("POST", "/api/recommendations/run").status, 200);
	CHECK(desk.asked(1));
	CHECK_EQ(desk.call("POST", "/api/recommendations/run").status, 409);
	(void)desk.begin("/api/recommendations/run");
	CHECK_STR(desk.text("SELECT COUNT(*) FROM recommendation_runs"), "1");
	(void)desk.call("POST", "/api/recommendations/cancel");
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "recommendation"), "failed: superseded");
	CHECK_STR(desk.text("SELECT status || error FROM recommendation_runs"), "cancelleduser_cancelled");
}

TEST(recommendation_chain_cancel, "おすすめのチェーン: 取り消すと LLM を打ち切り、行を取り消しにして、すぐに作り直せる") {
	Desk desk(std::vector<std::string>(9, ""));
	(void)desk.begin("/api/recommendations/run");
	CHECK(desk.asked(1));
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	CHECK(Desk::eventually([&] { return !desk.runs.is_running(); }));
	CHECK_STR(desk.text("SELECT status || error FROM recommendation_runs"), "cancelled取り消しました");
}

TEST(recommendation_chain_force, "おすすめのチェーン: force なら、動いているものを取り消して作り直す。途中のものがあれば busy で終わる") {
	Desk desk(std::vector<std::string>(20, ""));
	CHECK_EQ(desk.call("POST", "/api/recommendations/run").status, 200);
	(void)desk.begin("/api/recommendations/run", R"(,"force":true)");
	CHECK(Desk::eventually([&] { return desk.text("SELECT group_concat(status) FROM (SELECT status FROM recommendation_runs ORDER BY id)") == "cancelled,running"; }));
	//force で始めたものには、相乗りできない
	const std::string other = R"({"ctx":{"chain":"22222222-2222-4222-8222-222222222222","call":"1","unitLimit":256}})";
	const Json refused = Json::parse(desk.call("POST", "/api/recommendations/run", other).body);
	CHECK_STR(status_of(refused, "recommendation"), "failed: busy");
}

TEST(making_interrupted, "おすすめ: 本体が終わるときに途中だった回は、作っている途中のまま残る") {
	Desk desk(std::vector<std::string>(9, ""));
	desk.runs.stop();
	CHECK(desk.maker.start(false));
	CHECK(Desk::eventually([&] { return desk.chains.watch(true, "recommendation", "") == std::nullopt; }));
	CHECK_STR(desk.text("SELECT status FROM recommendation_runs"), "running");
}
