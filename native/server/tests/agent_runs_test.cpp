// Domain: ai-hub
//始め方と結果は native/parity/cases/agents.mjs で Node 版と比べる。ここは、止まるときと上限 (わざと変えた所)
#ifndef _WIN32
#include "agents/runs.hpp"

#include <chrono>
#include <fstream>

#include "agents/store.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "settings/store.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

db::Database new_db(const std::string& cli) {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	settings::save(db, { { "llm.bin.gemini", cli } });
	return db;
}

struct Fixture {
	explicit Fixture(const std::string& script, std::chrono::milliseconds patience = std::chrono::minutes(1))
		: database(new_db(write_cli(script))),
		  runs({ .database = database, .data_dir = dir.path(), .record = [](db::Database&, const activity::NewEvent&) {}, .env = [](const char*) { return std::nullopt; }, .stop = is_stopping, .log = {}, .patience = patience }) {}
	~Fixture() { *is_stopping = true; }

	std::string write_cli(const std::string& script) {
		const std::filesystem::path path = dir.path() / "cli.sh";
		std::ofstream(path) << "#!/bin/sh\n" << script << "\n";
		std::filesystem::permissions(path, std::filesystem::perms::owner_all);
		return path.string();
	}
	Json start() {
		return runs.start(Json::object({ { "id", 1 }, { "title", "作業" } }), Json::object({ { "id", 1 }, { "name", "p" }, { "path", dir.path().string() } }), "gemini", "");
	}
	Json row(double id) {
		return database.with([&](db::Database& db) { return agents::find_run(db, id); });
	}
	Json wait(double id) {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
		while (runs.is_running(id) && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(std::chrono::milliseconds(20));
		return row(id);
	}

	runtime::TempDir dir{ "memoria-agent-test" };
	std::shared_ptr<std::atomic<bool>> is_stopping = std::make_shared<std::atomic<bool>>(false);
	db::SharedDatabase database;
	agents::Runs runs;
};

}

TEST(agent_runs_shutdown, "任せた作業: 本体が終わるときは止めて、「進行中」のまま残さない") {
	Fixture fixture("sleep 60");
	CHECK_STR(fixture.start().at("status").as_string(), "running");
	*fixture.is_stopping = true;
	fixture.runs.stop();
	CHECK_STR(fixture.row(1).at("status").as_string(), "cancelled");
	CHECK(fixture.row(1).at("finished_at").is_string());
}

TEST(agent_runs_patience, "任せた作業: 長すぎれば止めて、失敗にする") {
	Fixture fixture("echo started; sleep 60", std::chrono::milliseconds(500));
	(void)fixture.start();
	const Json row = fixture.wait(1);
	CHECK_STR(row.at("status").as_string(), "failed");
	CHECK(row.at("exit_code").is_null());
	CHECK(row.at("summary").as_string().ends_with("started"));
}

TEST(agent_runs_cancelled, "任せた作業: 利用者が止めたものは、止まったあとも中止のまま残る") {
	Fixture fixture("sleep 60");
	(void)fixture.start();
	CHECK(!fixture.runs.cancel(1).has_value());
	CHECK_STR(fixture.wait(1).at("status").as_string(), "cancelled");
}

TEST(agent_runs_left_behind, "任せた作業: 前の本体が見届けなかったものだけを失敗にする") {
	Fixture fixture("true");
	fixture.database.with([](db::Database& db) {
		db.exec("INSERT INTO agent_runs (id, agent, status, mode) VALUES (1, 'gemini', 'running', 'local'), (2, 'gemini', 'pending', 'concordia'), (3, 'gemini', 'running', 'concordia'), (4, 'gemini', 'done', 'local')");
		CHECK_EQ(agents::settle_interrupted_runs(db, "2026-01-01T00:00:00.000Z"), std::size_t{ 2 });
		CHECK_STR(testing_support::scalar_text(db, "SELECT group_concat(status || ':' || COALESCE(finished_at, '-'), ' ') FROM (SELECT * FROM agent_runs ORDER BY id)"),
			"failed:2026-01-01T00:00:00.000Z failed:2026-01-01T00:00:00.000Z running:- done:-");
	});
}

TEST(agent_runs_limit, "任せた作業: 同時に走らせるのは 8 つまで。止めれば、また始められる") {
	Fixture fixture("sleep 60");
	for (int i = 0; i < 8; ++i) (void)fixture.start();
	CHECK_THROWS(fixture.start());
	CHECK(!fixture.runs.cancel(3).has_value());
	(void)fixture.wait(3);
	CHECK(fixture.runs.cancel(3).has_value());
	CHECK_EQ(fixture.start().at("id").as_number(), 9.0);
}

TEST(agent_paths, "Concordia の作業の置き場所: 区切りと大文字・小文字の違いを無視して比べる") {
	CHECK_STR(agents::comparable_path("E:\\Work\\Memoria\\"), "e:/work/memoria");
	CHECK_STR(agents::comparable_path("/"), "");
}
#endif
