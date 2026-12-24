// Domain: service-runtime
//起動と途切れの記録は native/parity/cases/activity.mjs で Node 版と比べる。ここは、書いている間と終わり方
#include "uptime/tracker.hpp"

#include <thread>

#include <lapilli/fs.hpp>
#include <memoria/shared/path_text.hpp>

#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

db::Database ready_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

std::string kinds(db::SharedDatabase& database) {
	return database.with([](db::Database& db) { return testing_support::scalar_text(db, "SELECT group_concat(type, ',') FROM (SELECT type FROM server_events ORDER BY id)"); });
}

}

TEST(uptime_clean_stop, "稼働の記録: 終わる合図は 1 度だけ書き、その後は heartbeat.json を書き換えない") {
	const runtime::TempDir dir("memoria-uptime-");
	db::SharedDatabase database(ready_db());
	{
		uptime::Tracker tracker(database, dir.path(), portus::Logger{});
		while (tracker.heartbeat().at("pid").is_null()) std::this_thread::yield();
		tracker.record_stop("SIGTERM");
		tracker.record_stop("SIGINT");
		CHECK_STR(tracker.heartbeat().at("signal").as_string(), "SIGTERM");
	}
	CHECK_STR(kinds(database), "start,stop");
	const uptime::Tracker next(database, dir.path(), portus::Logger{});
	CHECK(kinds(database).starts_with("start,stop,start"));
}

TEST(uptime_killed, "稼働の記録: 合図なしで終わると、次の起動で途切れとして分かる") {
	const runtime::TempDir dir("memoria-uptime-");
	db::SharedDatabase database(ready_db());
	lapilli::fs::write_file(dir.path() / "heartbeat.json", R"({"last_heartbeat_at":"2026-01-02T03:04:05.678Z"})");
	{ const uptime::Tracker tracker(database, dir.path(), portus::Logger{}); }
	CHECK_STR(kinds(database), "start,downtime");
	CHECK_STR(database.with([](db::Database& db) { return testing_support::scalar_text(db, "SELECT occurred_at || details_json FROM server_events WHERE type = 'downtime'"); }),
		R"(2026-01-02T03:04:05.678Z{"reason":"inferred from heartbeat gap"})");
}
