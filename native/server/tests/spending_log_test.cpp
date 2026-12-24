// Domain: spending-log
//応答・DB の行・Quaestor と LLM へ送るものは native/parity/cases/spending.mjs で Node 版と比べる。ここは、わざと変えた所と、作りにくい境目
#include "spending_log/advice.hpp"

#include <atomic>
#include <memory>
#include <string>

#include "canned_server.hpp"
#include "memory_db.hpp"
#include "spending_log/advice_prompt.hpp"
#include "spending_log/analytics.hpp"
#include "spending_log/contract.hpp"
#include "spending_log/local_llm.hpp"
#include "spending_log/relay_consent.hpp"
#include "spending_log/store.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

Json record(const std::string& id, const std::string& date, double amount) {
	return Json::object({
		{ "id", id }, { "privacy_class", "sensitive.financial_location" }, { "retention_scope", "local_only" }, { "llm_relay_scope", "diary_only" }, { "source_kind", "receipt" },
		{ "date", date }, { "occurred_at", nullptr }, { "amount", amount }, { "currency", "JPY" },
		{ "place", Json::object({ { "name", "店" }, { "google_place_id", nullptr }, { "google_maps_url", nullptr }, { "location", nullptr } }) },
		{ "payment", Json::object({ { "kind", "cash" }, { "label", nullptr } }) }, { "items", Json::array() }, { "purchase_category", "food" },
		{ "expense", Json::object({ { "planned", nullptr }, { "rate", nullptr }, { "rule_id", nullptr } }) },
		{ "source_refs", Json::object({ { "transaction_id", nullptr }, { "receipt_ids", Json::array() } }) }, { "source_updated_at", date + "T00:00:00Z" },
	});
}

Json exported(Json::Array records) {
	return spending_log::check_export(Json::object({
		{ "schema_version", 1 }, { "privacy_class", "sensitive.financial_location" }, { "retention_scope", "local_only" }, { "llm_relay_scope", "diary_only" },
		{ "date_from", "2026-01-01" }, { "date_to", "2026-01-31" }, { "records", Json(std::move(records)) }, { "daily_summaries", Json::array() },
	}));
}

}

TEST(spending_consent, "支出: 同意した分だけが助言の範囲になり、取り消すと全部が戻る") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	CHECK(!spending_log::read_advice_settings(db).has_consent);
	(void)spending_log::replace_range(db, exported({ record("a", "2026-01-02", 100) }), "x", true);
	(void)spending_log::replace_range(db, exported({ record("a", "2026-01-02", 100), record("b", "2026-01-03", 100) }), "x", false);
	CHECK_EQ(testing_support::scalar_int(db, "SELECT count(*) FROM sensitive_spending_logs WHERE llm_relay_scope = 'diary_only'"), 2);
	CHECK_EQ(spending_log::apply_consent(db, true), 2);
	CHECK_EQ(spending_log::apply_consent(db, true), 0);
	CHECK_EQ(spending_log::apply_consent(db, false), 2);
}

TEST(spending_replace_rolls_back, "支出: 取り込みの途中で失敗したら、前の記録がそのまま残る") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	(void)spending_log::replace_range(db, exported({ record("a", "2026-01-02", 100) }), "x", false);
	db.exec("CREATE TRIGGER refuse BEFORE INSERT ON sensitive_spending_logs WHEN NEW.id = 'c' BEGIN SELECT RAISE(ABORT, 'x'); END");
	CHECK_THROWS(spending_log::replace_range(db, exported({ record("b", "2026-01-02", 5), record("c", "2026-01-02", 5) }), "x", false));
	CHECK_EQ(testing_support::scalar_int(db, "SELECT amount FROM sensitive_spending_logs WHERE id = 'a'"), 100);
	CHECK_EQ(testing_support::scalar_int(db, "SELECT count(*) FROM sensitive_spending_logs"), 1);
}

TEST(spending_prompt_amounts, "支出: 依頼文の金額は 3 桁ごとに区切る") {
	const Json records = Json::array({ record("a", "2025-12-05", 1'234'567), record("b", "2026-01-05", 999) });
	const std::string prompt = spending_log::advice_prompt(spending_log::analyze(records, "JPY", { "2025-12-01", "2026-01-31" }));
	CHECK(prompt.find("- 合計: 1,235,566 JPY\n") != std::string::npos);
	CHECK(prompt.find("- 直近月の前月比: -1,233,568 JPY (-100%)") != std::string::npos);
	CHECK(prompt.find("- 2026-01: 999 JPY (1 件)") != std::string::npos);
}

TEST(spending_llm_stays_local, "支出: 助言の送り先は、いつも設定した番地の相手") {
	testing_support::CannedServer server({ "HTTP/1.1 200 OK\r\ncontent-length: 45\r\nconnection: close\r\n\r\n{\"choices\":[{\"message\":{\"content\":\" ok \"}}]}  " });
	const std::string base = "http://127.0.0.1:" + std::to_string(server.port());
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	CHECK_STR(spending_log::ask_local_llm({ base + "//evil.test/v1", "m", "s", "u" }, stop).text, "ok");
	CHECK(server.requests().at(0).starts_with("POST //evil.test/v1/chat/completions HTTP/1.1\r\n"));
	CHECK_THROWS(spending_log::require_local_llm_url("http://127.0.0.1.evil.test/"));
	CHECK_THROWS(spending_log::require_local_llm_url("http://user@evil.test/"));
}
