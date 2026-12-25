// Domain: memo-and-diary
//日記・週報・GitHub の鍵の確かめを、チェーンで始めたときの単位と、行に残るもの
#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>

#include "canned_server.hpp"
#include "chains/ledger.hpp"
#include "diary/routes.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "settings/store.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

constexpr const char* kDay = "2026-03-07";
constexpr const char* kMonday = "2026-03-02";

std::string chat_reply(const std::string& text) {
	const std::string body = Json::object({ { "choices", Json::array({ Json::object({ { "message", Json::object({ { "content", text } }) } }) }) } }).dump();
	return "HTTP/1.1 200 OK\r\ncontent-type: application/json\r\ncontent-length: " + std::to_string(body.size()) + "\r\nconnection: close\r\n\r\n" + body;
}

//LLM は replies を順に返す偽の相手 (空文字列は、待たせたままにする)。GitHub は、つながらない番地にする
class Desk {
public:
	explicit Desk(std::vector<std::string> replies) : api(std::move(replies)), llm(runner_options()) {
		database.with([&](db::Database& db) {
			db.exec("INSERT INTO app_settings (key, value) VALUES ('llm.gamma.base_url', 'http://127.0.0.1:" + std::to_string(api.port()) + "/v1'), "
				"('llm.diary_work.provider', 'gamma'), ('llm.diary_highlights.provider', 'gamma'), ('llm.diary_weekly.provider', 'gamma')");
			db.exec("INSERT INTO visit_events (url, domain, visited_at) VALUES ('https://r.test/', 'r.test', '2026-03-07 03:00:00')");
		});
		table = diary::routes(deps(diaries), deps(weeklies));
		chains.start();
	}
	~Desk() {
		*stop = true;
		chains.request_stop();
		for (jobs::FifoQueue* queue : { &diaries, &weeklies }) {
			queue->request_stop();
			queue->join();
		}
		chains.join();
	}

	void run(const std::string& sql) {
		database.with([&](db::Database& db) { db.exec(sql); });
	}
	[[nodiscard]] std::string text(const char* sql) {
		return database.with([&](db::Database& db) { return testing_support::scalar_text(db, sql); });
	}
	portus::Reply post(const std::string& path, const std::string& more = "") const {
		const portus::Router router(table, { .strict_paths = true });
		const auto match = router.match("POST", path);
		portus::RequestContext ctx;
		ctx.params = match->params;
		ctx.body = std::string(R"({"ctx":{"chain":")") + kChain + R"(","call":"1","unitLimit":256})" + more + "}";
		return match->def->handler(ctx);
	}
	//終わるまで待った封筒
	Json finish() {
		Json envelope;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
		do {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			envelope = Json::parse(chains.read(false, { kChain, "1", 0 }).body);
		} while (envelope.at("chainState").as_string() == "pending" && std::chrono::steady_clock::now() < deadline);
		return envelope;
	}

	static constexpr const char* kChain = "11111111-1111-4111-8111-111111111111";
	std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
	runtime::TempDir dir{ "memoria-diary-chain" };
	diary::Entries entries{ dir.path() };
	db::SharedDatabase database{ filled() };
	testing_support::CannedServer api;
	llm::Runner llm;
	chains::Ledger chains{ dir.path(), portus::Logger{} };
	jobs::FifoQueue diaries{ portus::Logger{} };
	jobs::FifoQueue weeklies{ portus::Logger{} };
	http::Routes table;

private:
	static db::Database filled() {
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		return db;
	}
	llm::RunnerOptions runner_options() {
		llm::RunnerOptions out;
		out.config = [this] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); };
		out.stop = stop;
		return out;
	}
	diary::DiaryDeps deps(jobs::FifoQueue& queue) {
		const EnvLookup env = [](const char* name) -> std::optional<std::string> {
			return std::string_view(name) == "MEMORIA_GITHUB_API_BASE" ? std::optional<std::string>("http://127.0.0.1:9") : std::nullopt;
		};
		return { database, entries, llm, chains, queue, env, [](const push::Notice&) {} };
	}
};

Json unit_named(const Json& envelope, std::string_view name) {
	for (const Json& unit : envelope.at("trace").items()) {
		if (unit.at("name").as_string() == name) return unit;
	}
	return Json();
}

std::string state(const Json& envelope) {
	return envelope.at("chainState").as_string();
}

std::string status_of(const Json& envelope, std::string_view name) {
	return unit_named(envelope, name).at("status").as_string();
}

constexpr const char* kGithubSettings = "INSERT INTO diary_settings (key, value) VALUES ('github_user', 'someone'), ('github_token', 'dummy'); "
	"INSERT INTO repo_watch (provider, owner, name, html_url) VALUES ('github', 'a', 'b', 'x')";

}

TEST(diary_chain_day, "日記のチェーン: 段ごとの結果と、書き上がった日記が届く") {
	Desk desk({ chat_reply("設計をした\nWORK_MINUTES: 90"), chat_reply("よく進んだ") });
	CHECK_EQ(desk.post("/api/diary/2026-03-07/generate", R"(,"improve":"短く")").status, 200);
	const Json envelope = desk.finish();
	CHECK_STR(state(envelope), "succeeded");
	CHECK_STR(envelope.at("data").at("highlights").as_string(), "よく進んだ");
	CHECK_EQ(envelope.at("data").at("workMinutes").as_number(), 90.0);
	CHECK_STR(unit_named(envelope, "work").at("result").at("workContent").as_string(), "設計をした");
	CHECK_EQ(unit_named(envelope, "github-commits").at("result").at("commits").as_number(), 0.0);
	CHECK_STR(desk.text("SELECT status || work_minutes FROM diary_entries WHERE date = '2026-03-07'"), "done90");
	CHECK(desk.api.requests().front().find("短く") != std::string::npos);
	CHECK_EQ(desk.post("/api/diary/2026-3-7/generate").status, 400);
	CHECK_EQ(desk.post("/api/diary/2026-03-08/generate", R"(,"improve":3)").status, 400);
}

TEST(diary_chain_without_github, "日記と週報のチェーン: GitHub に届かなくても、コミット無しで書き上げる") {
	Desk desk({ chat_reply("本文"), chat_reply("見どころ") });
	desk.run(kGithubSettings);
	(void)desk.post("/api/diary/2026-03-07/generate");
	const Json day = desk.finish();
	CHECK_STR(state(day), "succeeded");
	CHECK_STR(unit_named(day, "github-commits").at("error").at("kind").as_string(), "github-unavailable");

	Desk weekly({ chat_reply("まとめ") });
	weekly.run(kGithubSettings);
	(void)weekly.post("/api/weekly/2026-03-07/generate");
	const Json week = weekly.finish();
	CHECK_STR(state(week), "succeeded");
	CHECK_STR(week.at("data").at("weekStart").as_string(), kMonday);
	CHECK_STR(status_of(week, "github-commits"), "failed");
	CHECK_EQ(unit_named(week, "week-totals").at("result").at("visits").as_number(), 1.0);
	CHECK(weekly.text("SELECT status || summary FROM weekly_reports").find("GitHub に届かなかった") != std::string::npos);
}

TEST(diary_chain_llm_fails, "日記のチェーン: 作業内容を書けなければ、見どころは飛ばし、理由は行にだけ残す") {
	Desk desk({ "HTTP/1.1 500 Oops\r\ncontent-length: 6\r\nconnection: close\r\n\r\nsecret" });
	(void)desk.post("/api/diary/2026-03-07/generate");
	const Json envelope = desk.finish();
	CHECK_STR(state(envelope), "failed");
	CHECK_STR(unit_named(envelope, "diary-day").at("error").at("kind").as_string(), "child-failed");
	CHECK_STR(unit_named(envelope, "work").at("error").at("kind").as_string(), "llm-failed");
	CHECK_STR(status_of(envelope, "highlights"), "skipped");
	CHECK(envelope.dump().find("secret") == std::string::npos);
	CHECK(desk.text("SELECT status || error FROM diary_entries").starts_with("error[work] "));
}

TEST(diary_chain_cancel, "日記と週報のチェーン: 取り消すと、前に書き上がっていたものはそのまま読め、作成中のまま残さない") {
	for (const bool was_done : { true, false }) {
		Desk desk({ "" });
		if (was_done) desk.run("INSERT INTO diary_entries (date, status, summary) VALUES ('2026-03-07', 'done', '前の日記')");
		(void)desk.post("/api/diary/2026-03-07/generate");
		while (desk.api.requests().empty()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
		(void)desk.chains.cancel(false, { Desk::kChain, "1", "stop-1", "user" });
		CHECK_STR(state(desk.finish()), "cancelled");
		while (desk.diaries.status().depth > 0) std::this_thread::sleep_for(std::chrono::milliseconds(2));
		CHECK_STR(desk.text("SELECT status || COALESCE(summary, '') || COALESCE(error, '') FROM diary_entries"), was_done ? "done前の日記" : "error作成を取り消しました");
	}
	Desk weekly({ "" });
	(void)weekly.post("/api/weekly/2026-03-07/generate");
	while (weekly.api.requests().empty()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
	(void)weekly.chains.cancel(false, { Desk::kChain, "1", "stop-1", "user" });
	CHECK_STR(state(weekly.finish()), "cancelled");
	while (weekly.weeklies.status().depth > 0) std::this_thread::sleep_for(std::chrono::milliseconds(2));
	CHECK_STR(weekly.text("SELECT status || error FROM weekly_reports"), "error作成を取り消しました");
}

TEST(diary_chain_token, "GitHub の鍵の確かめのチェーン: 問い合わせごとに分かれ、届かなくても答えを返す") {
	Desk desk({});
	desk.run(kGithubSettings);
	(void)desk.post("/api/diary/test-github");
	const Json envelope = desk.finish();
	CHECK_STR(state(envelope), "succeeded");
	CHECK(!envelope.at("data").at("ok").as_bool());
	CHECK_EQ(envelope.at("data").at("probes").items().size(), std::size_t{ 3 });
	CHECK_STR(unit_named(envelope, "public-profile").at("error").at("kind").as_string(), "github-unavailable");
	CHECK(envelope.dump().find("dummy") == std::string::npos);
}
