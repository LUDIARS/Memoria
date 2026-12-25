// Domain: daily-briefing
//節の中身と応答は native/parity/cases/briefing.mjs で Node 版と比べる。ここは、時計で動く所と文の分け方
#include "briefing/schedule.hpp"

#include <map>

#include <portus/text.hpp>

#include "briefing/routes.hpp"
#include "canned_server.hpp"
#include "chain_bench.hpp"
#include "js/date_parse.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

constexpr std::int64_t kMinute = 60'000;

std::int64_t at(const char* local) {
	return js::parse_date(local).value();
}

struct Fixture {
	explicit Fixture(settings::Patch more) : database(testing_support::memory_db()) {
		database.with([&](db::Database& db) {
			db::ensure_all_schemas(db);
			settings::save(db, { { "briefing.section.train", "0" }, { "briefing.section.weather", "0" }, { "briefing.section.environment", "0" }, { "briefing.section.news", "0" }, { "briefing.section.disaster", "0" } });
			settings::save(db, more);
		});
	}
	briefing::Materials materials() {
		return {
			.database = database, .articles_within = {},
			.unfinished_tasks = [this](double) { ++made; return std::vector<Json>{ Json::object({ { "title", "買う" }, { "status", "todo" } }) }; },
			.outside = { [](const char*) { return std::nullopt; }, nullptr },
		};
	}
	briefing::DiscordOutlet discord() {
		return { .is_ready = [this] { return is_ready; }, .post = [this](const std::vector<std::string>& parts) { posted.push_back(parts.at(0)); return true; } };
	}

	db::SharedDatabase database;
	runtime::TempDir dir{ "memoria-briefing-test" };
	chains::Ledger chains{ dir.path(), portus::Logger{} };
	bool is_ready = true;
	int made = 0;
	std::vector<std::string> posted;
};

}

TEST(briefing_schedule, "ブリーフィング: 送る時間帯に、間隔が空いてから 1 回だけ") {
	Fixture fixture({ { "briefing.interval_minutes", "30" } });
	briefing::Schedule schedule(fixture.materials(), fixture.discord(), fixture.chains, portus::Logger());
	schedule.run_at(at("2026-06-09T05:59:00"));
	CHECK_EQ(fixture.posted.size(), 0U);
	schedule.run_at(at("2026-06-09T06:00:00"));
	schedule.run_at(at("2026-06-09T06:29:59"));
	CHECK_EQ(fixture.posted.size(), 1U);
	schedule.run_at(at("2026-06-09T06:30:00"));
	schedule.run_at(at("2026-06-09T06:31:00"));
	CHECK_EQ(fixture.posted.size(), 2U);
	schedule.run_at(at("2026-06-09T22:59:00"));
	schedule.run_at(at("2026-06-09T23:00:00"));
	schedule.run_at(at("2026-06-10T00:00:00"));
	CHECK_EQ(fixture.posted.size(), 3U);
	CHECK(fixture.posted[0].ends_with("\n\n**📋 今日のタスク**\ntodo 1 件 / 進行中 0 件\n・買う"));
}

TEST(briefing_no_outlet, "ブリーフィング: 送り先が無ければ材料も集めず、間隔も使わない") {
	Fixture fixture({});
	fixture.is_ready = false;
	briefing::Schedule schedule(fixture.materials(), fixture.discord(), fixture.chains, portus::Logger());
	const std::int64_t noon = at("2026-06-09T12:00:00");
	schedule.run_at(noon);
	CHECK_EQ(fixture.made, 0);
	fixture.is_ready = true;
	schedule.run_at(noon + kMinute);
	CHECK_EQ(fixture.posted.size(), 1U);
	fixture.database.with([](db::Database& db) { settings::save(db, { { "briefing.discord", "0" } }); });
	schedule.run_at(noon + 40 * kMinute);
	fixture.database.with([](db::Database& db) { settings::save(db, { { "briefing.discord", "1" }, { "briefing.enabled", "0" } }); });
	schedule.run_at(noon + 41 * kMinute);
	CHECK_EQ(fixture.made, 1);
}

TEST(briefing_hora, "ブリーフィング: Hora へ送る。動いていなくても続ける") {
	testing_support::CannedServer hora({ "HTTP/1.1 200 OK\r\nconnection: close\r\ncontent-length: 0\r\n\r\n" });
	const std::string url = "http://127.0.0.1:" + std::to_string(hora.port()) + "/api/say";
	Fixture fixture({ { "briefing.hora.enabled", "1" }, { "briefing.hora.url", " " + url + " " } });
	const briefing::Settings settings = briefing::briefing_settings(fixture.database.with(settings::load));
	const auto in_step = [&](auto&& body) {
		(void)fixture.chains.run_here("test", "", [&](chains::Step& step) {
			body(step);
			return Json();
		});
	};
	briefing::Briefing made;
	in_step([&](chains::Step& step) { made = briefing::compose(fixture.materials(), settings, step); });
	const auto reaches_hora = [&](const briefing::Outlets& to, const std::string& address) {
		bool is_sent = false;
		in_step([&](chains::Step& step) { is_sent = briefing::deliver(made, to, address, {}, step).hora; });
		return is_sent;
	};
	const briefing::Outlets outlets = briefing::available_outlets(settings, {});
	CHECK(outlets.hora && !outlets.discord);
	CHECK(reaches_hora(outlets, settings.hora_url));
	const std::string request = hora.requests().at(0);
	CHECK(request.contains(R"({"source":"memoria-briefing","kind":"briefing","text":"ブリーフィング（)"));
	CHECK(request.ends_with(R"(【📋 今日のタスク】\ntodo 1 件 / 進行中 0 件\n・買う"})"));
	CHECK(!reaches_hora(outlets, "http://127.0.0.1:9/"));
	CHECK(!reaches_hora(outlets, "hora"));
}

TEST(briefing_parts, "ブリーフィング: Discord の 1 通の上限で、行の境目で分ける") {
	briefing::Briefing made{ at("2026-06-09T07:05:00"), { { "news", "見出し", {} } } };
	CHECK_STR(briefing::discord_parts({ made.made_at, {} }).at(0), "🗒️ **ブリーフィング**（07:05）\n\n");
	for (int i = 0; i < 60; ++i) made.sections[0].lines.push_back(std::string(97, 'x') + "😀");		//UTF-16 で 99
	const std::vector<std::string> parts = briefing::discord_parts(made);
	CHECK_EQ(parts.size(), 4U);
	for (const std::string& part : parts) CHECK(portus::utf16_length(part) <= 1900);
	CHECK_EQ(portus::utf16_length(parts[1]), 1899U);
	CHECK(parts[1].starts_with("x") && parts[1].ends_with("😀"));
}

TEST(briefing_chain, "ブリーフィングのチェーン: 節ごとに届き、取れなかった節も理由の行を持って残る") {
	testing_support::ChainBench bench({}, {});
	bench.run("INSERT INTO app_settings (key, value) VALUES ('briefing.section.train', '0'), ('briefing.section.weather', '0'), ('briefing.section.environment', '0'), ('briefing.section.disaster', '0')");
	std::vector<std::string> posted;
	const briefing::Materials materials{
		.database = bench.database, .articles_within = [](db::Database&, double, double) -> Json { throw std::runtime_error("読めない"); },
		.unfinished_tasks = [](double) { return std::vector<Json>{}; }, .outside = { [](const char*) { return std::nullopt; }, nullptr },
	};
	const briefing::DiscordOutlet discord{ .is_ready = [] { return true; }, .post = [&](const std::vector<std::string>& parts) { posted = parts; return !posted.empty(); } };
	bench.serve(briefing::routes(materials, discord, bench.chains));
	(void)bench.begin("/api/briefing/test");
	const Json envelope = bench.finish();
	CHECK_STR(testing_support::state_of(envelope), "succeeded");
	CHECK_STR(testing_support::status_of(envelope, "news"), "failed: storage-failed");
	CHECK_STR(testing_support::unit_named(envelope, "tasks").at("result").at("sections").items().front().at("key").as_string(), "tasks");
	CHECK_STR(envelope.at("data").dump(), R"({"sections":2,"discordPosted":true,"horaPosted":false})");
	CHECK(posted.at(0).contains("読めない"));
	CHECK_EQ(Json::parse(bench.call("GET", "/api/briefing/preview").body).at("blocks").items().size(), std::size_t{ 2 });
}
