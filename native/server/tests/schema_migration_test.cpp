// Domain: persistence
//古い DB からの引き上げ。新しい DB の形が Node 版と同じことは parity (native/parity) で見る
#include "db/schema/schema.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using testing_support::memory_db;
using testing_support::scalar_int;
using testing_support::scalar_text;

TEST(migrate_twice, "全スキーマ: 2 回流しても形が変わらない") {
	db::Database db = memory_db();
	db::ensure_all_schemas(db);
	const std::string dump = "SELECT group_concat(type || name || ifnull(sql, ''), '|') FROM (SELECT * FROM sqlite_schema ORDER BY type, name)";
	const std::string before = scalar_text(db, dump);
	db::ensure_all_schemas(db);
	CHECK_STR(scalar_text(db, dump), before);
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM pragma_foreign_key_check"), 0);
}

TEST(migrate_blackbox_v1, "判断ルール: 古い enabled 列から state と指紋を作る") {
	db::Database db = memory_db();
	db.exec(R"sql(CREATE TABLE blackbox_rules (
		id TEXT PRIMARY KEY, domain TEXT NOT NULL, description TEXT NOT NULL, when_json TEXT NOT NULL, output_json TEXT NOT NULL,
		confidence REAL NOT NULL DEFAULT 0.7, enabled INTEGER NOT NULL DEFAULT 0, source TEXT NOT NULL DEFAULT 'manual',
		approvals INTEGER NOT NULL DEFAULT 0, rejections INTEGER NOT NULL DEFAULT 0, priority INTEGER NOT NULL DEFAULT 0,
		created_at TEXT NOT NULL, updated_at TEXT NOT NULL);
		INSERT INTO blackbox_rules (id, domain, description, when_json, output_json, enabled, approvals, rejections, created_at, updated_at) VALUES
			('auto', 'd', '', '{"b":1,"a":2}', 'true', 1, 3, 0, '', ''),
			('trial', 'd', '', '{}', '', 1, 2, 9, '', ''),
			('retired', 'd', '', '{}', 'null', 0, 0, 3, '', ''),
			('candidate', 'd', '', '{}', 'null', 0, 9, 2, '', '');)sql");
	db::ensure_blackbox_schema(db);
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM blackbox_rules WHERE id = state"), 4);
	CHECK_STR(scalar_text(db, "SELECT fingerprint FROM blackbox_rules WHERE id = 'auto'"), R"({"output":true,"when":{"a":2,"b":1}})");
	CHECK_STR(scalar_text(db, "SELECT fingerprint FROM blackbox_rules WHERE id = 'trial'"), R"({"output":null,"when":{}})");
}

TEST(migrate_spending_check, "支出: 古い CHECK の表を作り直しても行はそのまま") {
	db::Database db = memory_db();
	db::ensure_spending_log_schema(db);
	const std::string current = scalar_text(db, "SELECT sql FROM sqlite_schema WHERE name = 'sensitive_spending_logs'");
	const std::string scopes = "IN ('diary_only', 'diary_and_spending_advice')";
	std::string old = current;
	old.replace(old.find(scopes), scopes.size(), "= 'diary_only'");
	db.exec("DROP TABLE sensitive_spending_logs");
	db.exec(old);
	db.exec(R"sql(INSERT INTO sensitive_spending_logs (id, privacy_class, retention_scope, llm_relay_scope, source_service, source_kind,
		occurred_on, amount, currency, payment_json, items_json, purchase_category, source_refs_json, source_updated_at, synced_at)
		VALUES ('x', 'sensitive.financial_location', 'local_only', 'diary_only', 'quaestor', 'receipt', '2026-01-02', 120, 'JPY', '{}', '[]', 'food', '[]', 't', 't'))sql");
	db::ensure_spending_log_schema(db);
	CHECK_EQ(scalar_int(db, "SELECT amount FROM sensitive_spending_logs WHERE id = 'x' AND llm_relay_scope = 'diary_only'"), 120);
	db.exec("UPDATE sensitive_spending_logs SET llm_relay_scope = 'diary_and_spending_advice'");
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM sqlite_schema WHERE name = 'idx_sensitive_spending_logs_date'"), 1);
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM sqlite_schema WHERE name = 'sensitive_spending_logs_migrate'"), 0);
}
