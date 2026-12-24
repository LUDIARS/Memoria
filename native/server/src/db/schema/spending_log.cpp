// Domain: persistence
//支出の記録 (server/spending-log/schema.ts)。この表の中身は端末の外へ出さない
#include <optional>
#include <string>

#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

//LLM へ渡してよい範囲。server/spending-log/relay-policy.ts の LLM_RELAY_SCOPES と同じ並び
constexpr const char* kRelayScopeCheck = "llm_relay_scope IN ('diary_only', 'diary_and_spending_advice')";

constexpr const char* kColumns =
	"id, privacy_class, retention_scope, llm_relay_scope, source_service, source_kind, "
	"occurred_on, occurred_at, amount, currency, "
	"place_name, google_place_id, google_maps_url, latitude, longitude, accuracy_m, "
	"payment_json, items_json, purchase_category, "
	"expense_planned, expense_rate, expense_rule_id, "
	"source_refs_json, source_updated_at, synced_at";

constexpr const char* kLogTableBody = R"sql((
      id                    TEXT PRIMARY KEY,
      privacy_class         TEXT NOT NULL
                            CHECK (privacy_class = 'sensitive.financial_location'),
      retention_scope       TEXT NOT NULL
                            CHECK (retention_scope = 'local_only'),
      llm_relay_scope       TEXT NOT NULL
                            CHECK (llm_relay_scope IN ('diary_only', 'diary_and_spending_advice')),
      source_service        TEXT NOT NULL
                            CHECK (source_service = 'quaestor'),
      source_kind           TEXT NOT NULL
                            CHECK (source_kind IN ('transaction', 'receipt')),
      occurred_on           TEXT NOT NULL,
      occurred_at           TEXT,
      amount                INTEGER NOT NULL CHECK (amount > 0),
      currency              TEXT NOT NULL,
      place_name            TEXT,
      google_place_id       TEXT,
      google_maps_url       TEXT,
      latitude              REAL,
      longitude             REAL,
      accuracy_m            REAL,
      payment_json          TEXT NOT NULL,
      items_json            TEXT NOT NULL,
      purchase_category     TEXT NOT NULL
                            CHECK (purchase_category IN ('food', 'clothing', 'toy', 'undetermined')),
      expense_planned       INTEGER CHECK (expense_planned IN (0, 1)),
      expense_rate          REAL CHECK (expense_rate >= 0 AND expense_rate <= 1),
      expense_rule_id       INTEGER,
      source_refs_json      TEXT NOT NULL,
      source_updated_at     TEXT NOT NULL,
      synced_at             TEXT NOT NULL
    ))sql";

//table はこのファイルの定数だけ
std::string log_table_ddl(const std::string& table) {
	return "CREATE TABLE IF NOT EXISTS " + table + " " + kLogTableBody;
}

//古い版は llm_relay_scope を 'diary_only' 固定の CHECK で作っていた。SQLite は CHECK を ALTER できないので、
//古い定義が残っているときだけ表を作り直す。行の値は移すだけで書き換えない (範囲を広げるのは本人の同意を当てるとき)
void migrate_relay_scope_check(Database& db) {
	auto stmt = db.prepare("SELECT sql FROM sqlite_master WHERE type = 'table' AND name = 'sensitive_spending_logs'");
	const std::optional<std::string> sql = stmt.first([](const auto& row) { return row.column_text(0); });
	if (!sql || sql->find(kRelayScopeCheck) != std::string::npos) return;

	lapilli::sqlite::Transaction tx(db);
	db.exec("DROP TABLE IF EXISTS sensitive_spending_logs_migrate");
	db.exec(log_table_ddl("sensitive_spending_logs_migrate"));
	db.exec(std::string("INSERT INTO sensitive_spending_logs_migrate (") + kColumns + ") SELECT " + kColumns + " FROM sensitive_spending_logs");
	db.exec("DROP TABLE sensitive_spending_logs");
	db.exec("ALTER TABLE sensitive_spending_logs_migrate RENAME TO sensitive_spending_logs");
	tx.commit();
}

constexpr const char* kCreateRest[] = {
	R"sql(CREATE INDEX IF NOT EXISTS idx_sensitive_spending_logs_date
      ON sensitive_spending_logs(occurred_on, currency))sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_sensitive_spending_logs_place
      ON sensitive_spending_logs(place_name, occurred_on))sql",
	R"sql(CREATE TABLE IF NOT EXISTS spending_advice_reports (
      id                INTEGER PRIMARY KEY AUTOINCREMENT,
      date_from         TEXT NOT NULL,
      date_to           TEXT NOT NULL,
      currency          TEXT NOT NULL,
      provider_label    TEXT NOT NULL,
      model             TEXT NOT NULL,
      analytics_json    TEXT NOT NULL,
      advice_markdown   TEXT NOT NULL,
      record_count      INTEGER NOT NULL,
      generated_at      TEXT NOT NULL
    ))sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_spending_advice_reports_range
      ON spending_advice_reports(date_to DESC, date_from DESC))sql",
};

}

void ensure_spending_log_schema(Database& db) {
	db.exec(log_table_ddl("sensitive_spending_logs"));
	migrate_relay_scope_check(db);
	run_statements(db, kCreateRest);
}

}
