// Domain: transit-rides
#include "transit/ride_detection.hpp"
#include "transit/station_import.hpp"
#include "transit/station_search.hpp"

#include <atomic>
#include <cmath>
#include <memory>
#include <optional>

#include "db/shared_database.hpp"
#include "js/date_parse.hpp"
#include "runtime/stop.hpp"

#include "canned_server.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

constexpr double kFirstMs = 1'772'668'800'000;		//2026-03-05T00:00:00Z
constexpr double kMeter = 1 / 111'000.0;

struct Moment {
	double seconds;
	double latitude;
	std::optional<double> speed_kmh;
};

//歩く・電車・駅での停車・速さの分からない点・3 分に足りない乗車・3 分ちょうどの乗車・まだ乗っている。期待値は、同じ点を Node 版 (transit-detect.ts) に渡した結果
constexpr Moment kTrack[] = {
	{ 0, 35, 0 }, { 60, 35.0001, 3 }, { 70, 35.0002, 4.99 }, { 80, 35.001, 25 }, { 140, 35.01, 70.4 }, { 200, 35.02, 0 }, { 260, 35.02, 1 }, { 320, 35.03, 60 }, { 380, 35.05, 5 },
	{ 400, 35.0502, 4 }, { 500, 35.0502, std::nullopt }, { 580, 35.0502, 2 }, { 600, 35.05, 30 }, { 700, 35.06, 30 }, { 720, 35.06, 0 }, { 900, 35.06, 0 },
	{ 1000, 35.06, 120 }, { 1180, 35.08, 40 }, { 1181, 35.08, 0 }, { 1361, 35.08, 0 }, { 1400, 35.08, 50 },
};

void add_station(db::Database& db, const std::string& name, const std::string& line, double latitude) {
	db.prepare("INSERT INTO stations (name, line, lat, lon) VALUES (?, ?, ?, 139)").bind_all(name, line, latitude).run();
}

db::Database travelled_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	for (const Moment& moment : kTrack) {
		db.prepare("INSERT INTO gps_locations (user_id, recorded_at, lat, lon, velocity_kmh) VALUES ('me', ?, ?, 139, ?)")
			.bind_all(js::iso_string(kFirstMs + moment.seconds * 1000), moment.latitude, moment.speed_kmh).run();
	}
	return db;
}

std::string names_of(const portus::Json& stations) {
	std::string out;
	for (const portus::Json& station : stations.items()) out += station.at("name").as_string() + "(" + station.at("lines").dump() + ") ";
	return out;
}

}

TEST(transit_detection, "移動: 速さの記録から乗車を見つけ、2 度目は足さない (Node 版と同じ)") {
	db::SharedDatabase database(travelled_db());
	database.with([](db::Database& db) {
		add_station(db, "始", "甲線", 35.0002 + 30 * kMeter);
		add_station(db, "遠い", "乙線", 35.0002 + 60 * kMeter);
		add_station(db, "終", "甲線", 35.0502);
		add_station(db, "次", "乙線", 35.08 - 49 * kMeter);
		add_station(db, "六", "", 35.06);
	});
	CHECK_STR(transit::to_json(transit::detect_rides(database, "")).dump(), R"({"scanned":21,"windows":2,"inserted":2,"station_resolved":4,"skipped_dup":0})");
	CHECK_STR(transit::to_json(transit::detect_rides(database, "")).dump(), R"({"scanned":21,"windows":2,"inserted":0,"station_resolved":0,"skipped_dup":2})");
	const std::string rides = database.with([](db::Database& db) {
		return testing_support::scalar_text(db, R"sql(
			SELECT group_concat(from_station || ' ' || to_station || ' ' || line_name || ' ' || substr(departure_at, 15, 5) || ' ' || substr(arrival_at, 15, 5) || ' ' || duration_min
			  || ' ' || gps_start_id || ' ' || gps_end_id || ' ' || max_speed_kmh || ' ' || notes, char(10)) FROM transit_rides)sql");
	});
	CHECK_STR(rides,
		"始 終 甲線 01:20 06:40 5 3 10 70.4 🛰 GPS 自動検出 (max 70 km/h, 30m + 0m 駅近傍)\n"
		"六 次 新幹線級 16:40 19:41 3 16 19 120.0 🛰 GPS 自動検出 (max 120 km/h, 0m + 49m 駅近傍)");
}

TEST(transit_unknown_station, "移動: 駅の分からない区間は、駅の一覧が入ってから見つかる") {
	db::SharedDatabase database(travelled_db());
	CHECK_EQ(transit::detect_rides(database, "").inserted, 0.0);
	database.with([](db::Database& db) {
		add_station(db, "六", "甲線", 35.06);
		add_station(db, "次", "乙線", 35.08);
	});
	CHECK_EQ(transit::detect_rides(database, "").inserted, 1.0);
	CHECK_STR(database.with([](db::Database& db) { return testing_support::scalar_text(db, "SELECT line_name FROM transit_rides"); }), "甲線 → 乙線");
}

TEST(station_search_order, "駅の検索: 始まりの合うもの、路線の端、近い順。位置が無ければ名前の順") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	add_station(db, "宿北", "甲線", 35.3);
	add_station(db, "宿南", "甲線", 35.1);
	add_station(db, "宿南", "乙線", 35.1);
	add_station(db, "新宿", "甲線", 35.0);
	add_station(db, "宿端", "甲線", 36);
	db.exec("UPDATE stations SET is_terminal = 1 WHERE name = '宿端'");
	CHECK_STR(names_of(transit::find_stations(db, { .name = " 宿 ", .origin = geo::Point{ 35, 139 }, .limit = 9 })), R"(宿端(["甲線"]) 宿南(["甲線","乙線"]) 宿北(["甲線"]) 新宿(["甲線"]) )");
	CHECK_STR(names_of(transit::find_stations(db, { .name = "宿", .limit = 2.9 })), R"(宿端(["甲線"]) 宿北(["甲線"]) )");
	CHECK_EQ(transit::find_stations(db, { .name = "　" }).items().size(), 0u);
}

TEST(station_import_stops, "駅の取り込み: 本体が終わるときは、続きを待たずに止まる。1 駅でもあれば聞きに行かない") {
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	testing_support::CannedServer server({ "" });		//返事をしない相手
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db::SharedDatabase database(std::move(db));
	const EnvLookup env = [&](const char*) { return std::optional("http://127.0.0.1:" + std::to_string(server.port()) + "/"); };
	const transit::StationImportDeps deps{ database, env, stop, portus::Logger{} };
	std::thread stopper([&] {
		while (server.requests().empty()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
		*stop = true;
	});
	bool is_stopped = false;
	try {
		transit::import_stations_if_empty(deps);
	} catch (const runtime::Stopped&) {
		is_stopped = true;
	}
	stopper.join();
	CHECK(is_stopped);
	database.with([](db::Database& own) { add_station(own, "あ", "い", 1); });
	transit::import_stations_if_empty(deps);
	CHECK_EQ(server.requests().size(), 1u);
}
