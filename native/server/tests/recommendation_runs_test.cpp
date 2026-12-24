// Domain: daily-briefing
#include "recommendations/runs.hpp"
#include "recommendations/store.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "memory_db.hpp"
#include "recommendations/maker.hpp"
#include "settings/store.hpp"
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

}

TEST(one_run_at_a_time, "おすすめ: 作っている間は始めず、replace なら前の回を取り消して始める") {
	db::SharedDatabase database(full_db());
	std::vector<std::int64_t> launched;
	Runs runs(database, [&](Runs&, std::int64_t id) { launched.push_back(id); });
	CHECK(!runs.is_running());
	CHECK_EQ(runs.start(false).value_or(0), std::int64_t{ 1 });
	CHECK(runs.is_running());
	CHECK(!runs.start(false));
	CHECK_EQ(runs.start(true).value_or(0), std::int64_t{ 2 });
	CHECK_STR(states(database), "1:cancelled:superseded_by_force_run 2:running:");

	//取り消された回があとから終わっても、いまの回はそのまま
	runs.fail(1, "遅れて失敗");
	CHECK(runs.is_running());
	CHECK_STR(states(database), "1:cancelled:superseded_by_force_run 2:running:");
	runs.fail(2, "失敗");
	CHECK(!runs.is_running());
	CHECK_STR(states(database), "1:cancelled:superseded_by_force_run 2:error:失敗");
	CHECK_EQ(launched.size(), std::size_t{ 2 });
}

TEST(run_left_behind, "おすすめ: 前の起動で残った行も、作っている途中として扱い、取り消せる") {
	db::SharedDatabase database(full_db());
	database.with([](db::Database& db) { recommendations::insert_run(db); });
	Runs runs(database, [](Runs& own, std::int64_t id) { own.fail(id, "失敗"); });
	CHECK(!runs.start(false));
	const Runs::Cancelled first = runs.cancel("user_cancelled");
	CHECK_EQ(first.rows, std::int64_t{ 1 });
	CHECK(!first.had_in_flight);
	CHECK(runs.start(false).has_value());
	CHECK(!runs.is_running());
}

TEST(making_interrupted, "おすすめ: 本体が終わるときに途中だった回は、作っている途中のまま残る") {
	db::SharedDatabase database(full_db());
	database.with([](db::Database& db) { db.exec("INSERT INTO app_settings (key, value) VALUES ('llm.recommendation_agent.provider', 'gamma')"); });
	llm::RunnerOptions options;
	options.config = [&] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); };
	options.stop = std::make_shared<const std::atomic<bool>>(true);
	const std::function<llm::Config()> config = options.config;
	llm::Runner llm(std::move(options));
	{
		std::optional<recommendations::Maker> maker;
		Runs runs(database, [&](Runs& own, std::int64_t id) { maker->launch(own, id); });
		maker.emplace(recommendations::MakerDeps{ database, llm, config });
		CHECK(runs.start(false).has_value());
		maker.reset();
	}
	CHECK_STR(states(database), "1:running:");
}
