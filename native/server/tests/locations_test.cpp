// Domain: location-and-presence
#include "js/date_parse.hpp"
#include "locations/compress.hpp"
#include "locations/decimate.hpp"
#include "locations/inbox.hpp"
#include "locations/sent_fix.hpp"
#include "locations/store.hpp"

#include <stdexcept>
#include <vector>

#include <portus/text.hpp>

#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using locations::Outcome;
using portus::Json;

namespace {

constexpr double kFirstSeconds = 1'772'708'000;

struct Sent {
	double seconds;		//始めからの秒
	double latitude;
	double longitude;
};

//止まる・同じ時刻・飛ぶ・戻る・止まる・遅れて届く。期待値は、同じ点を Node 版 (db.ts) に渡した結果。
//遅れて届いた点だけは違う (Node 版は、最後の行の時刻を戻す)
constexpr Sent kTrack[] = {
	{ 0, 35, 139 }, { 60, 35.0001, 139 }, { 120, 35.0002, 139 }, { 120, 35.0002, 139 }, { 180, 35.0003, 139 }, { 240, 36.5, 139 },
	{ 300, 35.0003, 139 }, { 360, 35.0003, 139.0001 }, { 420, 35.0003, 139.0002 }, { 30, 35.0001, 139 },
};

locations::Fix fix_of(const Sent& sent) {
	locations::Fix fix;
	fix.device_id = "p";
	fix.recorded_at = js::iso_string((kFirstSeconds + sent.seconds) * 1000);
	fix.at = { sent.latitude, sent.longitude };
	return fix;
}

db::Database location_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

std::string rows_text(db::Database& db) {
	return testing_support::scalar_text(db, R"sql(
		SELECT group_concat(id || ' ' || substr(recorded_at, 12, 8) || ' ' || samples_count || ' ' || COALESCE(substr(samples_first_at, 12, 8), '-'), ' | ')
		FROM (SELECT * FROM gps_locations ORDER BY recorded_at))sql");
}

}

TEST(gps_insert, "位置: 止まっている間は最後の行を動かし、同じ時刻は書かない (Node 版と同じ)") {
	db::Database db = location_db();
	std::string outcomes;
	for (const Sent& sent : kTrack) {
		const locations::Stored stored = locations::insert(db, fix_of(sent));
		outcomes += (stored.outcome == Outcome::inserted ? 'i' : stored.outcome == Outcome::merged ? 'm' : 'd') + std::to_string(stored.id) + " ";
	}
	CHECK_STR(outcomes, "i1 i2 m2 d2 m2 i3 i4 i5 m5 i6 ");
	CHECK_STR(rows_text(db), "1 10:53:20 1 - | 6 10:53:50 1 - | 2 10:56:20 3 10:54:20 | 3 10:57:20 1 - | 4 10:58:20 1 - | 5 11:00:20 2 10:59:20");
}

TEST(gps_resent, "位置: まとめた点を送り直しても、増やさず、時刻も戻さない") {
	db::Database db = location_db();
	for (const double seconds : { 0, 60, 120, 180 }) (void)locations::insert(db, fix_of({ seconds, 35, 139 }));
	const std::string before = rows_text(db);
	CHECK(locations::insert(db, fix_of({ 120, 35, 139 })).outcome == Outcome::duplicate);
	CHECK_STR(rows_text(db), before);
}

TEST(gps_compress, "位置: 後からの圧縮で残る点と、届いた数の合計 (Node 版と同じ)") {
	db::Database db = location_db();
	for (const Sent& sent : kTrack) {
		const locations::Fix fix = fix_of(sent);
		db.prepare("INSERT INTO gps_locations (device_id, recorded_at, lat, lon) VALUES ('p', ?, ?, ?)").bind_all(fix.recorded_at, sent.latitude, sent.longitude).run();
	}
	CHECK_STR(locations::compress_history(db, std::nullopt).dump(), R"({"devices":[{"device_id":"p","before":10,"after":5,"deleted":5,"segments":3}],"total_deleted":5,"total_segments":3,"total_kept":5})");
	CHECK_STR(rows_text(db), "1 10:53:20 1 - | 5 10:56:20 5 10:53:50 | 6 10:57:20 1 - | 7 10:58:20 1 - | 9 11:00:20 2 10:59:20");
	CHECK_STR(locations::compress_history(db, "p", 1e9).dump(), R"({"devices":[{"device_id":"p","before":5,"after":2,"deleted":3,"segments":1}],"total_deleted":3,"total_segments":1,"total_kept":2})");
	CHECK_STR(rows_text(db), "1 10:53:20 1 - | 9 11:00:20 9 10:53:50");
	CHECK_STR(locations::compress_history(db, "無い端末").dump(), R"({"devices":[{"device_id":"無い端末","before":0,"after":0,"deleted":0,"segments":0}],"total_deleted":0,"total_segments":0,"total_kept":0})");
}

TEST(gps_decimate, "位置: 近い点を間引く。上限は 2 点目から見る (Node 版と同じ)") {
	Json points = Json::array();
	for (int i = 0; i < 10; ++i) points.push_back(Json::object({ { "lat", 35 + i * 0.001 }, { "lon", 139 } }));
	CHECK_EQ(locations::decimate(points, 250, 100).items().size(), std::size_t{ 4 });
	CHECK_EQ(locations::decimate(points, 100, 1).items().size(), std::size_t{ 2 });
	CHECK_EQ(locations::decimate(Json::array(), 100, 1).items().size(), std::size_t{ 0 });
}

TEST(sent_fix_time, "位置: 時刻は recorded_at・tst・受け取ったときの順。UTC に揃え、時刻でないものは断る") {
	const auto time_of = [](const char* body) { return std::get<locations::Fix>(locations::read_sent_fix(Json::parse(body), std::nullopt, 0)).recorded_at; };
	const auto is_refused = [](const char* body) { return std::holds_alternative<std::string>(locations::read_sent_fix(Json::parse(body), std::nullopt, 0)); };
	CHECK_STR(time_of(R"({"lat":1,"lon":2,"tst":1.0019,"recorded_at":"2026-01-02T03:04:05+09:00"})"), "2026-01-01T18:04:05.000Z");
	CHECK(is_refused(R"({"lat":1,"lon":2,"tst":1.0019,"recorded_at":"いつか"})"));
	CHECK_STR(time_of(R"({"lat":1,"lon":2,"tst":1.0019,"recorded_at":""})"), "1970-01-01T00:00:01.001Z");
	CHECK_STR(time_of(R"({"lat":1,"lon":2,"tst":"5"})"), "1970-01-01T00:00:00.000Z");
	CHECK(is_refused(R"({"lat":1,"lon":2,"tst":1e300})"));
}

TEST(inbox_followers, "位置: 書いた点だけを続きの処理へ渡し、1 つが失敗しても次へ進む") {
	db::SharedDatabase database(location_db());
	locations::LiveFeed feed;
	locations::Inbox inbox(database, feed, portus::Logger{});
	std::vector<std::int64_t> seen;
	inbox.follow([](std::int64_t, const locations::Fix&) { throw std::runtime_error("だめ"); });
	inbox.follow([&](std::int64_t id, const locations::Fix& fix) {
		database.with([](db::Database&) {});		//鍵は離れている
		if (fix.device_id == "p") seen.push_back(id);
	});
	for (const Sent& sent : kTrack) (void)inbox.accept(fix_of(sent));
	CHECK(seen == (std::vector<std::int64_t>{ 1, 2, 2, 2, 3, 4, 5, 5, 6 }));
}

TEST(date_parse, "Date.parse: 時差の無い日時はこの PC の時間帯、日付だけは UTC") {
	CHECK_EQ(js::parse_date("2026-01-02").value_or(0), std::int64_t{ 1'767'312'000'000 });
	CHECK_EQ(js::parse_date("2026-01-02 03:04:05+09:00").value_or(0), std::int64_t{ 1'767'290'645'000 });
	CHECK(!js::parse_date("x"));
	//時間帯は PC ごとに違うので、書いた時計の表示に戻ることを確かめる
	const std::optional<std::int64_t> local = js::parse_date("2026-07-02 03:04:05.678");
	CHECK(local.has_value());
	CHECK(js::parse_date("2026-07-02T03:04:05.678") == local);
	CHECK(*local % 1000 == 678);
}
