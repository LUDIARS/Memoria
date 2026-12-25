// Domain: furusato-gifts
//ふるさと納税: 見比べ (furusato) で届かない所。上限の計算・発送の知らせ・書かれていない項目を変えないこと
#include "furusato/arrival_notice.hpp"
#include "furusato/gift_app.hpp"
#include "furusato/limit_estimate.hpp"
#include "furusato/records.hpp"
#include "furusato/schema.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

db::Database open_memory() {
	db::Database database = testing_support::memory_db();
	furusato::ensure_schema(database);
	return database;
}

std::string estimate(double income, const char* status, double general, double specific, double rate, double other) {
	const Json limit = furusato::estimate_limit(Json::object({
		{ "annual_income_yen", income }, { "marital_status", status }, { "dependents_general", general }, { "dependents_specific", specific }, { "social_insurance_rate", rate }, { "other_deductions_yen", other },
	}));
	std::string out;
	for (const char* key : { "limitYen", "employmentIncomeYen", "incomeTaxRatePercent", "residentTaxIncomeLevyYen" }) out += (out.empty() ? "" : " ") + limit.at(key).dump();
	return out;
}

}

TEST(furusato_limit, "ふるさと納税: 控除の上限 (Node 版と同じ)") {
	CHECK_STR(estimate(0, "single", 0, 0, 0.15, 0), "2000 0 5 0");
	CHECK_STR(estimate(1'625'000, "single", 0, 0, 0.15, 0), "11452 1075000 5 40125");
	CHECK_STR(estimate(1'800'000, "single", 0, 0, 0.15, 0), "13308 1180000 5 48000");
	CHECK_STR(estimate(5'000'000, "single", 0, 0, 0.15, 0), "61656 3560000 10 238000");
	CHECK_STR(estimate(7'123'456, "spouse_deduction", 1, 2, 0.1432, 120'000), "53381 5311110 5 218103");
	CHECK_STR(estimate(12'000'000, "single", 0, 0, 0.1, 0), "255168 10050000 23 842000");
	CHECK_STR(estimate(60'000'000, "spouse_deduction", 0, 0, 0.05, 0), "2466646 58050000 45 5429000");
	CHECK_STR(estimate(1e15, "single", 0, 0, 0, 0), "45397798100740 999999998050000 45 99999999762000");
}

TEST(furusato_arrival, "ふるさと納税: 発送の知らせは 2 回まで。届けられなければ印を付けない") {
	db::SharedDatabase database(open_memory());
	const auto add = [&](const char* name, const Json& start, const Json& end, const Json& arrived, const Json& notified, const Json& reminded) {
		database.with([&](db::Database& db) {
			db::execute(db, "INSERT INTO plugin_furusato_nozei_gifts (year, municipality, product_name, amount_yen, expected_ship_start, expected_ship_end, arrived_at, notified_at, reminded_at, created_at, updated_at) "
				"VALUES (2026, '町', ?, 1, ?, ?, ?, ?, ?, 'c', 'u')", { name, start, end, arrived, notified, reminded });
		});
	};
	const Json none;
	add("今日から", "2026-03-15", none, none, none, none);
	add("明日から", "2026-03-16", none, none, none, none);
	add("予定なし", none, "2026-02-01", none, none, none);
	add("着いた", "2026-03-12", none, "2026-03-14", none, none);
	add("13 日", "2026-02-01", "2026-03-02", none, "n", none);
	add("14 日", "2026-02-01", "2026-03-01", none, "n", none);
	add("2 度目も済み", "2026-02-01", "2026-03-01", none, "n", "r");
	add("両方まだ", "2026-02-01", "2026-02-10", none, none, none);
	add("読めない終わり", "0", "1 月ごろ", none, "n", none);
	add("空の終わり", "0", "", none, "n", none);

	std::vector<std::string> sent;
	bool is_reachable = false;
	const auto run = [&] {
		sent.clear();
		return furusato::announce_arrivals(database, [&](const std::string& text) {
			if (is_reachable) sent.push_back(text);
			return is_reachable;
		}, js::parse_date("2026-03-15T12:00:00").value_or(0));
	};
	CHECK_EQ(run(), std::size_t{ 0 });
	is_reachable = true;
	CHECK_EQ(run(), std::size_t{ 3 });
	if (sent.size() == 3) {
		CHECK_STR(sent[0], "🎁 ふるさと納税「町 14 日」が発送予定期間を過ぎても未到着チェックのままです。到着していれば記録してください。");
		CHECK_STR(sent[1], "🎁 ふるさと納税「町 両方まだ」が発送時期です。到着を確認してください。");
		CHECK_STR(sent[2], "🎁 ふるさと納税「町 今日から」が発送時期です。到着を確認してください。");
	}
	CHECK_EQ(run(), std::size_t{ 1 });
	if (sent.size() == 1) CHECK_STR(sent[0], "🎁 ふるさと納税「町 両方まだ」が発送予定期間を過ぎても未到着チェックのままです。到着していれば記録してください。");
	CHECK_EQ(run(), std::size_t{ 0 });
}

TEST(furusato_bookmark_edit, "ふるさと納税: 気になる品を直すとき、書かれていない項目は変えない") {
	db::SharedDatabase database(open_memory());
	llm::Runner runner{ llm::RunnerOptions{} };
	const runtime::TempDir dir("memoria-furusato-test");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	furusato::GiftApp app({ .database = database, .llm = runner, .chains = ledger, .announce = {}, .record_donation = [](db::Database&, double) {}, .log = {} });
	CHECK(!app.is_open());
	const http::Routes routes = app.routes();
	const auto ask = [&](std::string_view method, const char* path, const char* id, const char* body) {
		portus::RequestContext ctx;
		ctx.params = Json::object({ { "id", id } });
		ctx.body = body;
		const auto route = std::ranges::find_if(routes, [&](const portus::RouteDef& each) { return each.method == method && each.path == path; });
		return Json::parse(route->handler(ctx).body).at("bookmark");
	};
	constexpr const char* kList = "/plugins/furusato-nozei/api/bookmarks";
	constexpr const char* kOne = "/plugins/furusato-nozei/api/bookmarks/{id}";
	CHECK_STR(ask("POST", kList, "", R"({"url":"https://a.test/","product_name":"米","memo":"前のメモ"})").at("status").as_string(), "watching");
	CHECK(app.is_open());
	CHECK_STR(ask("PATCH", kOne, "1", R"({"status":"dismissed"})").at("memo").as_string(), "前のメモ");
	const Json edited = ask("PATCH", kOne, "1", R"({"memo":"新しいメモ","status":"知らない印"})");
	CHECK_STR(edited.at("memo").as_string(), "新しいメモ");
	CHECK_STR(edited.at("status").as_string(), "dismissed");
	CHECK(ask("PATCH", kOne, "9", R"({"memo":"x"})").is_null());
	app.stop();
}

TEST(furusato_donated_twice, "ふるさと納税: 続けて寄付にしても、返礼品と傾向は 1 つだけ。無くせない項目は消せない") {
	db::SharedDatabase database(open_memory());
	llm::Runner runner{ llm::RunnerOptions{} };
	const runtime::TempDir dir("memoria-furusato-test");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	std::vector<double> donated;
	furusato::GiftApp app({ .database = database, .llm = runner, .chains = ledger, .announce = {}, .record_donation = [&](db::Database&, double amount) { donated.push_back(amount); }, .log = {} });
	const http::Routes routes = app.routes();
	const auto ask = [&](std::string_view method, const std::string& path, const char* body) {
		portus::RequestContext ctx;
		ctx.params = Json::object({ { "id", "1" } });
		ctx.body = body;
		const auto route = std::ranges::find_if(routes, [&](const portus::RouteDef& each) { return each.method == method && each.path == "/plugins/furusato-nozei/api/" + path; });
		return route->handler(ctx);
	};
	(void)ask("POST", "bookmarks", R"({"url":"https://a.test/","product_name":"米"})");
	const auto donate = [&] { return Json::parse(ask("PATCH", "bookmarks/{id}", R"({"status":"donated","amount_yen":5000})").body).at("gift").at("id"); };
	const Json first = donate();
	CHECK(first.is_number() && donate() == first);
	CHECK_EQ(donated, (std::vector<double>{ 5000 }));
	CHECK_EQ(ask("PATCH", "gifts/{id}", R"({"municipality":null})").status, 400);
	CHECK_EQ(ask("PATCH", "gifts/{id}", R"({"municipality":"町"})").status, 200);

	(void)ask("DELETE", "gifts/{id}", "");
	CHECK(donate().is_number());
	CHECK_EQ(donated.size(), std::size_t{ 2 });
	app.stop();
}
