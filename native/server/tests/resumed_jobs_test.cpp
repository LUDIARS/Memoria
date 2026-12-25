// Domain: service-runtime
//前に終わったときに途中だったものを、「作成中」のまま残さない (要約は summary_jobs_test、任せた作業は agent_runs_test)
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>

#include "applications/application_jobs.hpp"
#include "diary/diary_jobs.hpp"
#include "diary/weekly_jobs.hpp"
#include "dig/store.hpp"
#include "domains/domain_jobs.hpp"
#include "memory_db.hpp"
#include "page_metadata/page_jobs.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"
#include "word_clouds/store.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

//積んだ数だけを見るため、仕事は受け取って捨てる
class Bench {
public:
	Bench() : database(filled()), llm(options()) {}

	void run(const std::string& sql) {
		database.with([&](db::Database& db) { db.exec(sql); });
	}
	[[nodiscard]] std::string text(const char* sql) {
		return database.with([&](db::Database& db) { return testing_support::scalar_text(db, sql); });
	}
	[[nodiscard]] diary::DiaryDeps diary_deps() {
		//GitHub には、つながらない番地を渡す
		const EnvLookup env = [](const char* name) -> std::optional<std::string> {
			return std::string_view(name) == "MEMORIA_GITHUB_API_BASE" ? std::optional<std::string>("http://127.0.0.1:9") : std::nullopt;
		};
		return { database, entries, llm, chains, queue, env, [](const push::Notice&) {} };
	}
	void drop_jobs() { queue.request_stop(); }

	std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
	runtime::TempDir dir{ "memoria-resumed-test" };
	diary::Entries entries{ dir.path() };
	db::SharedDatabase database;
	llm::Runner llm;
	chains::Ledger chains{ dir.path(), portus::Logger{} };
	jobs::FifoQueue queue{ portus::Logger{} };

private:
	static db::Database filled() {
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		return db;
	}
	llm::RunnerOptions options() {
		llm::RunnerOptions out;
		out.config = [this] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); };
		out.stop = stop;
		return out;
	}
};

}

TEST(weekly_without_github, "週報: GitHub に届かないときは、理由を残して失敗にする") {
	Bench bench;
	bench.run("INSERT INTO diary_settings (key, value) VALUES ('github_user', 'someone'); INSERT INTO repo_watch (provider, owner, name, html_url) VALUES ('github', 'a', 'b', 'x')");
	diary::enqueue_weekly(bench.diary_deps(), "2026-03-02");
	while (bench.queue.status().depth > 0) std::this_thread::yield();
	CHECK_STR(bench.text("SELECT status || ':' || (error <> '') FROM weekly_reports"), "error:1");
}

TEST(resumed_weekly, "週報: 前に終わったときに途中だったものを積み直す") {
	Bench bench;
	bench.drop_jobs();
	bench.run("INSERT INTO weekly_reports (week_start, week_end, month, week_in_month, status) VALUES "
		"('2026-03-02', '2026-03-08', '2026-03', 1, 'pending'), ('2026-03-09', '2026-03-15', '2026-03', 2, 'done'), ('2026-03-16', '2026-03-22', '2026-03', 3, 'pending')");
	CHECK_EQ(diary::enqueue_pending_weeklies(bench.diary_deps()), (std::vector<std::string>{ "2026-03-16", "2026-03-02" }));
}

TEST(resumed_diary, "日記: 生成を始めた日だけを積み直し、メモだけの日は頼まれるまで作らない") {
	Bench bench;
	bench.drop_jobs();
	const std::string today = bench.text("SELECT date('now', 'localtime')");
	const std::string yesterday = bench.text("SELECT date('now', '-1 day', 'localtime')");
	bench.database.with([&](db::Database& db) {
		diary::EntryPatch memo;
		memo.date = today;
		memo.notes = "メモだけ";
		bench.entries.save(db, memo);
		diary::EntryPatch started;
		started.date = yesterday;
		started.status = "pending";
		started.large.metrics = Json::object({ { "date", yesterday } });
		bench.entries.save(db, started);
	});
	CHECK_EQ(diary::enqueue_pending_diaries(bench.diary_deps()), std::vector<std::string>{ yesterday });
}

TEST(resumed_catalogs, "分類: 待ちのまま残ったものを、新しい順に 20 件まで積み直す") {
	Bench bench;
	bench.drop_jobs();
	bench.run("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 25) INSERT INTO domain_catalog (domain, status) SELECT i || '.test', 'pending' FROM n;"
		"INSERT INTO domain_catalog (domain, status) VALUES ('done.test', 'done');"
		"INSERT INTO applications (process_name, status) VALUES ('a.exe', 'pending'), ('b.exe', 'done');"
		"INSERT INTO page_metadata (url, status) VALUES ('https://a.test/', 'pending'), ('https://b.test/', 'error')");
	CHECK_EQ(domains::enqueue_pending_domains({ bench.database, bench.llm, bench.queue, bench.chains }), std::size_t{ 20 });
	CHECK_EQ(applications::enqueue_pending_applications({ bench.database, bench.llm, bench.queue, bench.chains }), std::size_t{ 1 });
	CHECK_EQ(page_metadata::enqueue_pending_pages({ bench.database, bench.llm, bench.queue, bench.stop, {} }), std::size_t{ 1 });
}

TEST(interrupted_without_material, "ディグとワードクラウド: 途中だったものは、材料が残っていないので失敗にする") {
	Bench bench;
	bench.run("INSERT INTO dig_sessions (id, query, status) VALUES (1, 'a', 'pending'), (2, 'b', 'done');"
		"INSERT INTO word_clouds (id, origin, label, status) VALUES (1, 'dig', 'a', 'pending'), (2, 'dig', 'b', 'error')");
	bench.database.with([](db::Database& db) {
		CHECK_EQ(dig::fail_interrupted(db), std::size_t{ 1 });
		CHECK_EQ(word_clouds::fail_interrupted(db), std::size_t{ 1 });
	});
	CHECK_STR(bench.text("SELECT group_concat(status || (error IS NOT NULL), ' ') FROM (SELECT * FROM dig_sessions ORDER BY id)"), "error1 done0");
	CHECK_STR(bench.text("SELECT group_concat(status || (error IS NOT NULL), ' ') FROM (SELECT * FROM word_clouds ORDER BY id)"), "error1 error0");
}
