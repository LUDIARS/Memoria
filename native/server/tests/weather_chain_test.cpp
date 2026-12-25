// Domain: environment-sensing
//予報の突き合わせと雨のまとめを、チェーンで始めたときの単位と、控えに残るもの
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/util.hpp>

#include "blackbox/engine.hpp"
#include "chain_bench.hpp"
#include "js/local_time.hpp"
#include "test.hpp"
#include "weather/briefing_maker.hpp"
#include "weather/routes.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kEnsemble = "/api/weather/ensemble";
constexpr const char* kBriefing = "/api/weather/briefing";

//Open-Meteo は、今日の終わりに雨と答える (緯度 9 の場所だけは失敗)。MET Norway は、いつも失敗
std::string answer(const std::string& request) {
	if (!request.starts_with("GET /v1/forecast") || request.contains("latitude=9&")) return canned_json(Json::object({}), 500);
	const std::string hour = js::local_date(portus::now_ms()) + "T23:00";
	return canned_json(Json::object({ { "hourly", Json::object({
		{ "time", Json::array({ hour }) }, { "precipitation", Json::array({ 1.5 }) }, { "precipitation_probability", Json::array({ 60 }) }, { "weather_code", Json::array({ 61 }) },
	}) } }));
}

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies = {}) : ChainBench(std::move(replies), { "weather_rain_verify", "weather_likely_place" }) {
		run("INSERT INTO app_settings (key, value) VALUES ('weather.sources.enabled', 'open-meteo-gfs,metno')");
		serve(weather::ensemble_routes(deps(), briefings, chains));
	}
	~Desk() {
		*stop = true;
		chains.request_stop();
		chains.join();		//仕事が下のものを使っている
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	weather::WeatherDeps deps() {
		return { database, engine, llm, [this](const char* name) { return std::string_view(name).ends_with("_BASE") ? std::optional("http://127.0.0.1:" + std::to_string(forecasts.port())) : std::nullopt; }, stop };
	}
	void add_home(const char* name, double latitude) {
		run("INSERT INTO work_locations (name, latitude, longitude, is_home) VALUES ('" + std::string(name) + "', " + std::to_string(latitude) + ", 139.5, 1)");
	}
	std::string snapshots() { return text("SELECT COUNT(*) FROM weather_ensemble_snapshots"); }

	CannedServer forecasts{ answer };
	blackbox::Engine engine{ database };
	weather::BriefingMaker briefings{ deps(), chains };
};

const std::string kRainy = chat_reply(R"({"willRain":true,"confidence":0.9,"rationale":"雨"})");

}

TEST(weather_ensemble_chain, "予報の突き合わせのチェーン: 答えない相手があっても、ほかの予報をまとめて残す") {
	Desk desk;
	(void)desk.begin(kEnsemble, R"(,"lat":"35.5","lon":"139.25","label":"海")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	const Json data = envelope.at("data");
	CHECK_STR(data.at("lat").as_string() + " " + data.at("source").as_string(), "35.5 query");
	CHECK_STR(data.at("hours_all").items().front().at("maxPrecipMm").as_string(), "1.5");
	CHECK_EQ(unit_named(envelope, "aggregate").at("result").at("failed").as_number(), 1);
	CHECK_STR(desk.text("SELECT label FROM weather_ensemble_snapshots"), "海");
}

TEST(weather_ensemble_failed, "予報の突き合わせのチェーン: どの相手も答えなければ失敗にして、控えを残さない。場所が無ければ断る") {
	Desk desk;
	CHECK_EQ(desk.begin(kEnsemble).status, 400);
	(void)desk.begin(kEnsemble, R"(,"lat":"9","lon":"1")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK_STR(status_of(envelope, "aggregate"), "failed: no-source");
	CHECK_STR(desk.snapshots(), "0");
}

TEST(weather_briefing_chain, "雨のまとめのチェーン: 少し前に作ったものがあれば、控えも判断も増やさない。頼めば作り直す") {
	Desk desk({ kRainy, kRainy });
	desk.add_home("自宅", 35.5);
	(void)desk.briefings.make_checked();		//朝の知らせ
	(void)desk.begin(kBriefing);
	const Json reused = desk.finish().at("data");
	CHECK(reused.at("reused").as_bool() && reused.at("anyRain").as_bool());
	CHECK_STR(desk.snapshots(), "1");

	(void)desk.call("POST", kBriefing, R"({"ctx":{"chain":"22222222-2222-4222-8222-222222222222","call":"1","unitLimit":256},"force":true})");
	CHECK(ChainBench::eventually([&] { return desk.text("SELECT COUNT(*) FROM blackbox_decisions") == "2"; }));
	CHECK_STR(desk.snapshots(), "2");
}

TEST(weather_briefing_failed, "雨のまとめのチェーン: 予報の取れない場所は、判断せずに失敗にする") {
	Desk desk;
	desk.add_home("山", 9);
	(void)desk.begin(kBriefing);
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK_STR(status_of(envelope, "place"), "failed: child-failed");
	CHECK_STR(status_of(envelope, "judge"), "skipped");
	CHECK_STR(desk.text("SELECT COUNT(*) FROM blackbox_decisions"), "0");
}

TEST(weather_chain_off, "天気のチェーン: 機能が切ってあれば断る。場所を登録していなければ、聞かずに終える") {
	Desk desk;
	(void)desk.begin(kBriefing);
	CHECK_STR(desk.finish().at("data").at("entries").dump(), "[]");
	desk.run("INSERT INTO app_settings (key, value) VALUES ('features.weather.enabled', '0')");
	for (const char* path : { kEnsemble, kBriefing, "/api/weather/targets" }) CHECK_EQ(desk.begin(path).status, 404);
}
