// Domain: native-foundation
//ほかのサービスと外のページを待つ口を、チェーンで頼んだとき (Steam・LINE・使用量・開発量・場所の名前・横断検索・目標・帰宅の知らせ)
#include <chrono>
#include <future>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "chain_bench.hpp"
#include "clever_search/routes.hpp"
#include "dev_throughput/routes.hpp"
#include "goals/evaluations.hpp"
#include "home_presence/routes.hpp"
#include "line/routes.hpp"
#include "line_relay/links.hpp"
#include "line_relay/routes.hpp"
#include "line_relay/talk_turns.hpp"
#include "line_relay/token.hpp"
#include "llm_usage/remaining.hpp"
#include "llm_usage/routes.hpp"
#include "locations/inbox.hpp"
#include "locations/routes.hpp"
#include "steam/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

std::optional<std::string> nothing(const std::string&) {
	return std::nullopt;
}

//環境変数の代わり。1 つだけ決める
EnvLookup env_of(const std::string& name, const std::string& value) {
	return [name, value](const std::string& asked) { return asked == name ? std::optional(value) : std::nullopt; };
}

std::string address_of(const ChainBench& bench) {
	return "http://127.0.0.1:" + std::to_string(bench.api.port());
}

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

std::size_t count_units(const Json& envelope, std::string_view name) {
	std::size_t count = 0;
	for (const Json& unit : envelope.at("trace").items()) count += unit.at("name").as_string() == name ? 1 : 0;
	return count;
}

}

TEST(steam_chain, "Steam のチェーン: どこからも読めなければ失敗し、調べる名前が無ければすぐ終わる") {
	ChainBench bench({ canned_json(Json::object({}), 503) }, {});
	bench.run("INSERT INTO app_settings (key, value) VALUES ('steam.web_api_key', 'k'), ('steam.steam_id', '1')");
	const std::string base = address_of(bench);
	const std::string empty_dir = bench.dir.path().string();
	const EnvLookup env = [&](const std::string& name) -> std::optional<std::string> {
		if (name == "MEMORIA_STEAM_API_BASE" || name == "MEMORIA_STEAM_STORE_BASE") return base;
		return name == "MEMORIA_STEAM_PATH" || name == "HOME" || name == "USERPROFILE" ? std::optional(empty_dir) : std::nullopt;
	};
	steam::Collector collector({ .database = bench.database, .chains = bench.chains, .env = env, .stop = bench.stop, .register_application = {}, .log = {} });
	bench.serve(steam::routes(bench.database, collector, bench.chains));
	(void)bench.begin("/api/activity/steam/sample-now");
	const Json taken = bench.finish();
	CHECK_STR(state_of(taken), "failed");
	CHECK_STR(status_of(taken, "web-api"), "failed: steam-unavailable");
	CHECK_STR(status_of(taken, "local-files"), "failed: steam-not-found");
	CHECK_STR(status_of(taken, "save"), "skipped");
	const Json today = Json::parse(bench.call("POST", "/api/activity/steam/sample-now").body);
	CHECK_STR(today.at("source").as_string(), "none");
	CHECK_STR(bench.call("POST", "/api/activity/steam/resolve-now").body, R"({"resolved":0,"notFound":0,"errors":0})");
	collector.stop();
}

TEST(line_test_chain, "LINE の試し送りのチェーン: 設定が無ければ断り、LINE が断れば line-refused で終わる") {
	ChainBench bench({ canned_json(Json::object({ { "message", "bad token" } }), 401) }, {});
	bench.serve(line::routes(bench.database, nothing, { address_of(bench), bench.stop }, bench.chains));
	CHECK_STR(refusal(bench.begin("/api/line/test")), "409 MEMORIA_CONFLICT");
	bench.run("INSERT INTO app_settings (key, value) VALUES ('features.line.channel_access_token', 'fake'), ('features.line.to', 'U1')");
	(void)bench.begin("/api/line/test");
	CHECK_STR(status_of(bench.finish(), "push"), "failed: line-refused");
}

TEST(line_relay_chain, "LINE の中継のチェーン: 1 件の失敗でほかの返事を失わず、返事は単位の結果にも入る") {
	ChainBench bench({}, {});
	bench.run("INSERT INTO line_relay_links (talk, linked_at) VALUES ('user:a', 'x')");
	const line_relay::ConversationDeps deps{ bench.database, {
		.create_task = {}, .list_today_tasks = [](const line_relay::Moment&) -> std::vector<std::string> { throw std::runtime_error("no answer"); }, .append_diary = {},
	}, {} };
	bench.serve(line_relay::routes(deps, nothing, bench.chains));
	const char* path = "/api/integrations/line/webhook";
	const std::string events = R"(,"events":[{"type":"message","replyToken":"r1","source":{"type":"user","userId":"a"},"message":{"type":"text","text":"きょうのタスク"}},)"
		R"({"type":"message","replyToken":"r2","source":{"type":"user","userId":"a"},"message":{"type":"text","text":"タスク 卵"}}])";
	CHECK_STR(refusal(bench.begin(path, events)), "409 MEMORIA_NOT_CONFIGURED");
	const std::string token = bench.database.with(line_relay::issue_token);
	CHECK_STR(refusal(bench.begin(path, events)), "401 MEMORIA_UNAUTHENTICATED");

	portus::RequestContext ctx;
	ctx.method = "POST";
	ctx.path = path;
	ctx.remote_addr = "127.0.0.1";
	ctx.headers.add("host", "127.0.0.1:1");
	ctx.headers.add("content-type", "application/json");
	ctx.headers.add("authorization", "Bearer " + token);
	ctx.body = std::string(R"({"ctx":{"chain":")") + ChainBench::kChain + R"(","call":"1","unitLimit":256})" + events + "}";
	(void)portus::Router(bench.table, { .strict_paths = true }).match("POST", path)->def->handler(ctx);
	const Json envelope = bench.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "event"), "failed: actio-unavailable");
	CHECK_EQ(count_units(envelope, "event"), std::size_t{ 2 });
	CHECK_EQ(envelope.at("data").at("replies").items().size(), std::size_t{ 2 });
}

TEST(line_talk_turns, "LINE の中継: 同じトークの要求は、先に届いたものが終わるまで待つ") {
	line_relay::TalkTurns turns;
	auto first = turns.take({ "user:a" });
	const auto other = turns.take({ "user:b" });
	const auto second = turns.take({ "user:a", "user:c" });
	other->wait({});		//別のトークは待たない
	std::future<void> waiting = std::async(std::launch::async, [&] { second->wait({}); });
	CHECK(waiting.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);
	first.reset();
	waiting.get();
}

TEST(llm_remaining_chain, "契約の残量のチェーン: 点は封筒に入る数まで間引き、終わりの点を残し、割合は文字列にする") {
	Json points = Json::array();
	for (int i = 1; i <= 5000; ++i) points.push_back(Json::object({ { "ts", i }, { "provider", i % 2 ? "a" : "b" }, { "plan", nullptr }, { "used5hPct", 1.5 }, { "usedWeeklyPct", nullptr }, { "reset5hAt", 10.5 }, { "resetWeeklyAt", nullptr } }));
	const Json view = llm_usage::remaining_for_chain(Json::object({ { "points", std::move(points) } }));
	const std::vector<Json>& kept = view.at("points").items();
	CHECK(kept.size() <= 1000 && kept.size() > 900);
	CHECK_STR(kept.back().dump(), R"({"ts":5000,"provider":"b","plan":null,"used5hPct":"1.5","usedWeeklyPct":null,"reset5hAt":10,"resetWeeklyAt":null})");
	CHECK_EQ(kept.at(kept.size() - 2).at("ts").as_number(), 4999);
}

TEST(llm_usage_chain, "使用量のチェーン: 記録が無くても終わり、届かない相手は任意の単位の失敗になる") {
	ChainBench bench({ canned_json(Json::object({}), 503), canned_json(Json::object({}), 503) }, {});
	const std::string home = bench.dir.path().string();
	const EnvLookup env = [&, base = address_of(bench)](const std::string& name) -> std::optional<std::string> {
		if (name == "GENIUS_URL") return base;
		return name == "HOME" || name == "USERPROFILE" ? std::optional(home) : std::nullopt;
	};
	llm_usage::UsageSync sync({ bench.database, env, bench.chains, [] { return llm::Config{}; }, bench.stop, {} });
	bench.serve(llm_usage::routes({ bench.database, sync, bench.chains, env, bench.stop }));
	CHECK_STR(refusal(bench.begin("/api/llm-usage/remaining", R"(,"range":"2w")")), "400 MEMORIA_INVALID_ARGUMENT");
	CHECK_STR(refusal(bench.begin("/api/llm-usage/remaining")), "409 MEMORIA_NOT_CONFIGURED");
	CHECK_EQ(bench.call("POST", "/api/llm-usage/remaining", "{}").status, 404);
	(void)bench.begin("/api/llm-usage/sync");
	const Json envelope = bench.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "genius-cards"), "failed: genius-unavailable");
	CHECK(envelope.at("data").at("inventoryCaptured").as_bool());
	CHECK_STR(sync.status().at("state").as_string(), "complete");
}

TEST(throughput_chain, "開発量のチェーン: GitHub の上限に当たれば行数は数えず、根は終わる") {
	ChainBench bench({ canned_json(Json::object({}), 403) }, {});
	dev_throughput::Collector collector({ .database = bench.database, .chains = bench.chains, .env = env_of("MEMORIA_GITHUB_API_BASE", address_of(bench)), .stop = bench.stop, .log = {}, .search_gap = {} });
	bench.serve(dev_throughput::routes(bench.database, collector, bench.chains));
	(void)bench.begin("/api/dev-throughput/sync");
	const Json envelope = bench.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "merges"), "failed: revisor-unavailable");
	CHECK_STR(status_of(envelope, "commits"), "failed: github-limited");
	CHECK_EQ(count_units(envelope, "code-lines"), std::size_t{ 0 });
	CHECK_EQ(envelope.at("data").at("errors").items().size(), std::size_t{ 2 });
	CHECK(!collector.status().at("running").as_bool());
	CHECK(collector.status().at("lastError").as_string().contains("GitHub"));
}

TEST(place_names_chain, "場所の名前のチェーン: 50 点ごとの束で進み、機能が切ってあれば断る") {
	ChainBench bench({}, {});
	locations::LiveFeed feed;
	locations::Inbox inbox(bench.database, feed, {});
	const locations::PlaceNames names{
		.unresolved = [](double limit) { return std::vector<place_names::Fix>(static_cast<std::size_t>(limit)); },
		.resolve = [](std::span<const place_names::Fix> fixes, double, const runtime::StopFlag&) { return fixes.size() / 10; },
		.recent_errors = {},
	};
	bench.serve(locations::routes({ .database = bench.database, .inbox = inbox, .place_names = names, .env = nothing, .chains = bench.chains }));
	bench.run("INSERT INTO app_settings (key, value) VALUES ('features.tracks.enabled', '0')");
	CHECK_STR(refusal(bench.begin("/api/locations/resolve-all")), "403 MEMORIA_FORBIDDEN");
	bench.run("DELETE FROM app_settings WHERE key = 'features.tracks.enabled'");
	(void)bench.begin("/api/locations/resolve-all", R"(,"limit":120)");
	const Json envelope = bench.finish();
	CHECK_EQ(count_units(envelope, "point-batch"), std::size_t{ 3 });
	CHECK_STR(envelope.at("data").dump(), R"({"processed":120,"ok":108,"failed":12,"reset":0})");
}

TEST(search_chain, "横断検索のチェーン: Actio に届かなくても、手元の記録だけの報告を作り、番号で返す") {
	ChainBench bench({}, {});
	const auto no_tasks = []() -> std::vector<Json> { throw std::runtime_error("no answer"); };
	bench.serve(clever_search::routes(bench.database, no_tasks, bench.chains, {}));
	CHECK_STR(refusal(bench.begin("/api/clever-search", R"(,"query":" ")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)bench.begin("/api/clever-search", R"(,"query":"Memoria")");
	const Json envelope = bench.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "tasks"), "failed: actio-unavailable");
	CHECK(!envelope.at("data").at("cached").as_bool());
	CHECK(envelope.at("data").at("report").is_null());
	const std::string id = envelope.at("data").at("reportId").dump();
	CHECK_STR(Json::parse(bench.call("GET", "/api/clever-search/reports/" + id).body).at("report").at("unavailable").dump(), R"(["task"])");
}

TEST(goals_chain, "目標の記録のチェーン: 題名を引けなくても記録を返し、読めない月は断る") {
	ChainBench bench({}, {});
	bench.run("INSERT INTO goal_eval_logs (goal_id, date, status, evaluated_at) VALUES (7, '2026-01-02', 'doing', 'x')");
	const goals::GoalSource source{ .goals = {}, .everything = []() -> std::vector<Json> { throw std::runtime_error("no answer"); } };
	bench.serve(goals::routes(bench.database, source, bench.chains));
	CHECK_STR(refusal(bench.begin("/api/goal-evals", R"(,"month":"")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)bench.begin("/api/goal-evals", R"(,"month":"2026-01")");
	const Json envelope = bench.finish();
	CHECK_STR(status_of(envelope, "titles"), "failed: actio-unavailable");
	CHECK_STR(envelope.at("data").dump(), R"({"items":[{"id":1,"goal_id":7,"date":"2026-01-02","status":"doing","evaluated_at":"x","goal_title":null}]})");
}

TEST(presence_chain, "帰宅の知らせの試し送りのチェーン: 1 つでも届けば終わり、どこにも届かなければ失敗する") {
	for (const bool has_line : { true, false }) {
		ChainBench bench({}, {});
		bench.run(R"(INSERT INTO app_settings (key, value) VALUES ('features.home_presence.rules', '[{"id":"r1","name":"x","event":"arrive","includeTasks":false,"destinations":[{"kind":"line"},{"kind":"discord","channel":"task"}]}]'))");
		std::vector<std::string> sent;
		const home_presence::NoticeDeps deps{
			.database = bench.database, .select_tasks = {},
			.senders = { .line = [&](const std::string& text) { sent.push_back(text); return has_line; }, .discord = {} }, .log = {},
		};
		bench.serve(home_presence::routes(deps, nothing, bench.chains));
		CHECK_STR(refusal(bench.begin("/api/home-presence/rules/none/test")), "404 MEMORIA_NOT_FOUND");
		(void)bench.begin("/api/home-presence/rules/r1/test");
		const Json envelope = bench.finish();
		CHECK_STR(state_of(envelope), has_line ? "succeeded" : "failed");
		CHECK_STR(status_of(envelope, "sends"), has_line ? "succeeded" : "failed: undelivered");
		CHECK_EQ(count_units(envelope, "destination"), std::size_t{ 2 });
		CHECK_EQ(sent.size(), std::size_t{ 1 });
	}
}
