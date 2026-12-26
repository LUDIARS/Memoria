// Domain: daily-briefing
#include "recommendations/runs.hpp"
#include "recommendations/store.hpp"

#include <memory>
#include <vector>

#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using recommendations::Runs;

namespace {

db::Database full_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

std::string states(db::SharedDatabase& database) {
	return database.with([](db::Database& db) { return testing_support::scalar_text(db, "SELECT group_concat(id || ':' || status || ':' || COALESCE(error, ''), ' ') FROM (SELECT * FROM recommendation_runs ORDER BY id)"); });
}


//始めた回と、やめさせたか
struct Started {
	std::vector<std::int64_t> ids;
	std::vector<std::shared_ptr<bool>> stopped;

	Runs::Begin begin() {
		return [this](std::int64_t id) {
			ids.push_back(id);
			auto flag = stopped.emplace_back(std::make_shared<bool>(false));
			return [flag] { *flag = true; };
		};
	}
};

}

TEST(one_run_at_a_time, "おすすめ: 作っている間は始めず、replace なら前の回を取り消して始める") {
	db::SharedDatabase database(full_db());
	Started started;
	Runs runs(database);
	CHECK(!runs.is_running());
	CHECK_EQ(runs.start(false, started.begin()).value_or(0), std::int64_t{ 1 });
	CHECK(runs.is_running());
	CHECK(!runs.start(false, started.begin()));
	CHECK_EQ(runs.start(true, started.begin()).value_or(0), std::int64_t{ 2 });
	CHECK_STR(states(database), "1:cancelled:superseded_by_force_run 2:running:");
	CHECK(*started.stopped[0] && !*started.stopped[1]);
	CHECK(!runs.is_current(1) && runs.is_current(2));

	//取り消された回があとから終わっても、いまの回はそのまま
	runs.fail(1, "遅れて失敗");
	runs.withdraw(1, "遅れて取り消し");
	CHECK(runs.is_running());
	CHECK_STR(states(database), "1:cancelled:superseded_by_force_run 2:running:");
	runs.fail(2, "失敗");
	CHECK(!runs.is_running());
	CHECK_STR(states(database), "1:cancelled:superseded_by_force_run 2:error:失敗");
	CHECK_EQ(started.ids, (std::vector<std::int64_t>{ 1, 2 }));
}

TEST(run_cancelled, "おすすめ: 取り消すと、その回だけをやめさせる。本体が終わるときは、あとから始めた回もやめさせる") {
	db::SharedDatabase database(full_db());
	Started started;
	Runs runs(database);
	(void)runs.start(false, started.begin());
	const Runs::Cancelled first = runs.cancel("user_cancelled");
	CHECK_EQ(first.rows, std::int64_t{ 1 });
	CHECK(first.had_in_flight);
	CHECK(*started.stopped[0]);
	(void)runs.start(false, started.begin());
	CHECK(!*started.stopped[1]);
	runs.stop();
	CHECK(*started.stopped[1]);
	(void)runs.start(true, started.begin());
	CHECK(*started.stopped[2]);
	CHECK_STR(states(database), "1:cancelled:user_cancelled 2:cancelled:superseded_by_force_run 3:running:");
}

TEST(run_left_behind, "おすすめ: 前の起動で残った行は、起動したときに失敗にして、すぐに始められる") {
	db::SharedDatabase database(full_db());
	database.with([](db::Database& db) { recommendations::insert_run(db); });
	Started started;
	Runs runs(database);
	CHECK(!runs.is_running());
	CHECK_STR(states(database), "1:error:interrupted by restart");
	CHECK(runs.start(false, started.begin()).has_value());
}
