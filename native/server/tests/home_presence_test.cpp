// Domain: home-presence-notice
//要求と応答は native/parity/cases/home-presence.mjs で Node 版と比べる。ここは、時計で動く判定と、送る決まり
#include "home_presence/watcher.hpp"

#include <vector>

#include "home_presence/legacy_triggers.hpp"
#include "home_presence/place.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::home_presence;
using portus::Json;

namespace {

constexpr std::int64_t kMinute = 60'000;
constexpr Radii kRadii{ .home_m = 150, .near_m = 1000, .margin_m = 50 };

std::int64_t at(const char* iso) {
	return js::parse_date(iso).value();
}

db::Database new_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

//緯度 0.001 度が、およそ 111 m
void add_fix(db::Database& db, double north, std::int64_t when, const char* accuracy = "10") {
	db.exec(("INSERT INTO gps_locations (user_id, recorded_at, lat, lon, accuracy_m) VALUES ('me', '" + js::iso_string(static_cast<double>(when)) + "', " + std::to_string(35 + north) + ", 139, " + accuracy + ")").c_str());
}

std::string event_name(const std::optional<Event>& event) {
	return event ? name_of(*event) : "-";
}

std::string setting(db::Database& db, const char* key) {
	return settings::load(db).text(key);
}

struct Fixture {
	Fixture() : database(new_db()) {
		database.with([](db::Database& db) {
			db.exec("INSERT INTO work_locations (name, latitude, longitude, is_home, radius_m) VALUES ('自宅', 35, 139, 1, 150)");
			settings::save(db, { { kConfigKey, R"({"enabled":true})" } });
		});
	}
	NoticeDeps deps() {
		return {
			.database = database,
			.select_tasks = [this](const tasks::Filter& filter, std::int64_t) {
				if (filter.categories.front() == "壊れた") throw std::runtime_error("Actio に届かない");
				return tasks;
			},
			.senders = { .line = [this](const std::string& text) { sent.push_back(text); return true; }, .discord = {} },
			.log = portus::Logger(),
		};
	}

	db::SharedDatabase database;
	std::vector<Json> tasks;
	std::vector<std::string> sent;
};

}

TEST(home_zone, "在宅: 家と近くの境目。出るときだけ余裕を足す") {
	const auto zone = [](double meters, std::optional<Zone> previous) { return std::string(name_of(classify(meters, previous, kRadii))); };
	CHECK_STR(zone(100, {}) + zone(600, {}) + zone(3000, {}), "homenearaway");
	CHECK_STR(zone(200, Zone::home) + zone(201, Zone::home) + zone(1050, Zone::home) + zone(1051, Zone::home), "homenearnearaway");
	CHECK_STR(zone(151, Zone::nearby) + zone(1050, Zone::nearby) + zone(1051, Zone::nearby) + zone(150, Zone::nearby), "nearnearawayhome");
	CHECK_STR(zone(1000, Zone::away) + zone(1001, Zone::away) + zone(150, Zone::away), "nearawayhome");
	//近くの半径が家の半径より小さくても、家の外側が近くになる
	CHECK_STR(name_of(classify(400, Zone::nearby, { .home_m = 380, .near_m = 300, .margin_m = 50 })), "near");
}

TEST(home_detect, "在宅: 出来事と、続けて知らせない間隔") {
	CHECK_STR(event_name(event_between(Zone::away, Zone::nearby)) + event_name(event_between(Zone::nearby, Zone::home)) + event_name(event_between(Zone::home, Zone::away)), "approacharrivedepart");
	CHECK_STR(event_name(event_between(Zone::nearby, Zone::away)) + event_name(event_between(Zone::home, Zone::home)), "--");

	const Detection first = detect(std::nullopt, Zone::home, 1000, 600'000);
	CHECK(!first.event);
	CHECK_STR(to_json(first.next).dump(), R"({"zone":"home","lastEventAt":{}})");
	const Detection left = detect(first.next, Zone::nearby, 10'000'000, 600'000);
	const Detection back = detect(left.next, Zone::home, 10'060'000, 600'000);
	CHECK_STR(event_name(left.event) + event_name(back.event), "departarrive");
	const Detection again = detect(back.next, Zone::nearby, 10'120'000, 600'000);
	CHECK(!again.event);
	CHECK_STR(to_json(again.next).dump(), R"({"zone":"near","lastEventAt":{"depart":10000000,"arrive":10060000}})");
	const Detection home = detect(again.next, Zone::home, 10'130'000, 600'000);
	CHECK_STR(event_name(detect(home.next, Zone::nearby, 10'600'000, 600'000).event), "depart");		//ちょうど間隔が空いたとき
}

TEST(home_evaluate, "在宅: 出発 → 近く → 到着。古い位置と精度の悪い点では状態も変えない") {
	Fixture fixture;
	const std::int64_t start = at("2026-10-13T10:00:00Z");
	fixture.database.with([&](db::Database& db) {
		const auto look = [&](std::int64_t now) {
			const std::string event = event_name(evaluate(db, now));
			return event + setting(db, kStateKey);
		};
		add_fix(db, 0, start - 16 * kMinute);
		CHECK_STR(look(start), "-");
		add_fix(db, 0, start - 2, "2000");
		CHECK_STR(look(start), "-");
		add_fix(db, 0, start - 1, "300");
		CHECK_STR(look(start), R"(-{"zone":"home","lastEventAt":{}})");
		add_fix(db, 0.03, start + kMinute);
		CHECK_STR(event_name(evaluate(db, start + kMinute)), "depart");
		CHECK(!evaluate(db, start + 2 * kMinute));
		add_fix(db, 0.006, start + 60 * kMinute);
		CHECK_STR(event_name(evaluate(db, start + 60 * kMinute)), "approach");
		add_fix(db, 0.0005, start + 62 * kMinute);
		CHECK_STR(event_name(evaluate(db, start + 62 * kMinute)), "arrive");
		CHECK_STR(setting(db, kStateKey), R"({"zone":"home","lastEventAt":{"approach":1791889200000,"depart":1791885660000,"arrive":1791889320000}})");

		settings::save(db, { { kConfigKey, R"({"enabled":false})" } });
		add_fix(db, 1, start + 63 * kMinute);
		CHECK(!evaluate(db, start + 63 * kMinute));
	});
}

TEST(home_place, "在宅: 自宅は作業場所が先、無ければ天気の固定の場所") {
	db::Database db = new_db();
	CHECK(!find_home(db, settings::load(db)));
	settings::save(db, { { "weather.fixed_lat", "35.1" }, { "weather.fixed_lon", "239.1" } });
	CHECK(!find_home(db, settings::load(db)));
	settings::save(db, { { "weather.fixed_lon", "139.1" } });
	CHECK_STR(find_home(db, settings::load(db))->source, "weather");
	db.exec("INSERT INTO work_locations (name, latitude, longitude, is_home, radius_m) VALUES ('職場', 1, 1, 0, 50), ('自宅', 35, 139, 1, NULL)");
	const Home home = find_home(db, settings::load(db)).value();
	CHECK_STR(home.source + home.name, "work_location自宅");
	CHECK_EQ(home.radius_m, 150);
}

TEST(home_announce, "在宅: 出来事に当たる有効な決まりだけを、1 回ずつ送る") {
	Fixture fixture;
	fixture.database.with([](db::Database& db) {
		settings::save(db, { { kRulesKey, R"([
			{"id":"broken","event":"depart","filter":{"categories":["壊れた"]},"destinations":[{"kind":"line"}]},
			{"id":"tasks","name":"買い物","event":"depart","filter":{"categories":["買い物"],"deadline":"all"},"destinations":[{"kind":"discord","channel":"task"},{"kind":"line"}]},
			{"id":"off","enabled":false,"event":"depart","includeTasks":false,"destinations":[{"kind":"line"}]},
			{"id":"hello","event":"arrive","message":"おかえり","includeTasks":false,"destinations":[{"kind":"line"}]}
		])" } });
	});
	const std::int64_t start = at("2026-10-13T10:00:00Z");
	Watcher watcher(fixture.deps());
	const auto move_to = [&](double north, std::int64_t when) {
		fixture.database.with([&](db::Database& db) { add_fix(db, north, when); });
		watcher.run_at(when);
	};
	move_to(0, start);
	move_to(0.03, start + kMinute);		//当たるタスクが無いので送らない
	CHECK_EQ(fixture.sent.size(), 0U);
	move_to(0, start + 2 * kMinute);
	fixture.tasks = { Json::object({ { "title", "牛乳" }, { "category", "買い物, memo,急ぎ" } }), Json::object({ { "title", "卵" }, { "category", nullptr } }) };
	move_to(0.03, start + 3 * kMinute);		//前の出発から 10 分経っていない
	move_to(0, start + 14 * kMinute);
	move_to(0.03, start + 15 * kMinute);
	watcher.run_at(start + 16 * kMinute);
	CHECK_EQ(fixture.sent.size(), 3U);
	CHECK_STR(fixture.sent[0] + fixture.sent[1], "おかえりおかえり");
	CHECK_STR(fixture.sent[2], "🚪 家出発したよね\n買い物 (2 件)\n・[買い物/急ぎ] 牛乳\n・卵");
}

TEST(home_legacy_triggers, "在宅: Discord の位置のきっかけを 1 回だけ移す") {
	db::Database db = new_db();
	constexpr const char* kTriggers = "features.discord.notify.triggers";
	settings::save(db, { { kTriggers, R"([{"id":"t1","trigger":{"type":"time","at":"08:00"}},null,
		{"id":"g1","name":"帰宅","enabled":true,"trigger":{"type":"gps","event":"arrive","radius_m":300},"filter":{"categories":["買い物"],"deadline":"all"},"channel":"task"}])" },
		{ kConfigKey, R"({"enabled":false,"nearRadiusM":700})" } });
	CHECK_EQ(move_gps_triggers(db), 1U);
	const std::vector<Rule> rules = load_rules(settings::load(db));
	CHECK_STR(to_json(rules).dump(),
		R"([{"id":"g1","name":"帰宅","enabled":true,"event":"arrive","message":"","includeTasks":true,"filter":{"categories":["買い物"],"deadline":"all"},"sendWhenEmpty":false,"destinations":[{"kind":"discord","channel":"task"}]}])");
	CHECK_STR(setting(db, kConfigKey), R"({"enabled":true,"nearRadiusM":700,"hysteresisM":50,"staleMin":15,"cooldownMin":10})");
	CHECK_STR(setting(db, kTriggers), R"([{"id":"t1","trigger":{"type":"time","at":"08:00"}},null])");
	settings::save(db, { { kTriggers, R"([{"trigger":{"type":"gps"}}])" } });
	CHECK_EQ(move_gps_triggers(db), 0U);
	CHECK_EQ(load_rules(settings::load(db)).size(), 1U);
}
