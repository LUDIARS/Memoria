// Domain: spending-log
//支出の写し直しと助言を、チェーンで始めたときの単位と、残る行
#include <optional>
#include <string>
#include <vector>

#include "chain_bench.hpp"
#include "spending_log/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kSync = "/api/spending-logs/sync";
constexpr const char* kAdvice = "/api/spending-logs/advice";
constexpr const char* kRange = R"(,"date_from":"2026-01-01","date_to":"2026-01-31")";

std::string exported(const char* date_to = "2026-01-31") {
	const Json record = Json::object({
		{ "id", "a" }, { "privacy_class", "sensitive.financial_location" }, { "retention_scope", "local_only" }, { "llm_relay_scope", "diary_only" }, { "source_kind", "receipt" },
		{ "date", "2026-01-02" }, { "occurred_at", nullptr }, { "amount", 100 }, { "currency", "JPY" },
		{ "place", Json::object({ { "name", "店" }, { "google_place_id", nullptr }, { "google_maps_url", nullptr }, { "location", nullptr } }) },
		{ "payment", Json::object({ { "kind", "cash" }, { "label", nullptr } }) }, { "items", Json::array() }, { "purchase_category", "food" },
		{ "expense", Json::object({ { "planned", nullptr }, { "rate", nullptr }, { "rule_id", nullptr } }) },
		{ "source_refs", Json::object({ { "transaction_id", nullptr }, { "receipt_ids", Json::array() } }) }, { "source_updated_at", "2026-01-02T00:00:00Z" },
	});
	return canned_json(Json::object({
		{ "schema_version", 1 }, { "privacy_class", "sensitive.financial_location" }, { "retention_scope", "local_only" }, { "llm_relay_scope", "diary_only" },
		{ "date_from", "2026-01-01" }, { "date_to", date_to }, { "records", Json::array({ record }) }, { "daily_summaries", Json::array() },
	}));
}

//Quaestor と、この端末の LLM の返事は、replies から順に返る
struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), {}) {
		const spending_log::RouteDeps deps{ database, [base = "http://127.0.0.1:" + std::to_string(api.port())](const char*) { return std::optional(base); }, stop, chains };
		run("INSERT INTO app_settings (key, value) VALUES ('spending_advice.local_llm_base_url', 'http://127.0.0.1:" + std::to_string(api.port()) + "/v1'), ('spending_advice.local_llm_model', 'm')");
		http::Routes routes = spending_log::sync_routes(deps);
		http::append(routes, spending_log::advice_routes(deps));
		serve(std::move(routes));
	}
	void consent() { (void)call("PUT", "/api/spending-logs/advice/settings", R"({"consent":true})"); }
	std::string records() { return text("SELECT COUNT(*) FROM sensitive_spending_logs"); }
};

}

TEST(spending_sync_chain, "支出のチェーン: Quaestor から受け取って、期間を置き換える") {
	Desk desk({ exported() });
	(void)desk.begin(kSync, kRange);
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(unit_named(envelope, "export").at("result").at("records").as_number(), 1);
	CHECK_EQ(envelope.at("data").at("inserted_or_updated").as_number(), 1);
	CHECK(!envelope.at("data").find("daily_summaries"));
	CHECK_STR(desk.records(), "1");
}

TEST(spending_sync_failed, "支出のチェーン: 違う期間が返ったら置き換えない。期間の形が違えば断る") {
	Desk desk({ exported("2026-01-30") });
	CHECK_EQ(desk.begin(kSync, R"(,"date_from":"x")").status, 400);
	(void)desk.begin(kSync, kRange);
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "export"), "failed: range-mismatch");
	CHECK_STR(status_of(envelope, "replace"), "skipped");
	CHECK_STR(desk.records(), "0");
}

TEST(spending_advice_chain, "支出のチェーン: 同意が無ければ LLM を呼ばずに失敗にし、あれば助言を残す") {
	Desk refused({});
	(void)refused.begin(kAdvice, kRange);
	const Json envelope = refused.finish();
	CHECK_STR(status_of(envelope, "analyze"), "failed: no-consent");
	CHECK_STR(status_of(envelope, "compose"), "skipped");

	Desk desk({ exported(), chat_reply("まとめ買いを減らす") });
	desk.consent();
	(void)desk.call("POST", kSync, R"({"date_from":"2026-01-01","date_to":"2026-01-31"})");
	(void)desk.begin(kAdvice, kRange);
	const Json done = desk.finish();
	CHECK_STR(state_of(done), "succeeded");
	CHECK_EQ(done.at("data").at("report").at("record_count").as_number(), 1);
	CHECK(done.dump().find("まとめ買い") == std::string::npos);		//金額や店の名前が入りうるので、記録に残さない
	CHECK_STR(desk.text("SELECT advice_markdown FROM spending_advice_reports"), "まとめ買いを減らす");
}
