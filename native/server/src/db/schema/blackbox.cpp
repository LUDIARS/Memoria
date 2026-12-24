// Domain: persistence
//成長型の判断ルールと、その判断の記録 (Lapilli packages/blackbox の ensureBlackboxSchema)
#include <string>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "blackbox/fingerprint.hpp"
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr std::size_t kRuleJsonDepth = 256;

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS blackbox_rules (
  id TEXT PRIMARY KEY,
  domain TEXT NOT NULL,
  description TEXT NOT NULL,
  when_json TEXT NOT NULL,
  output_json TEXT NOT NULL,
  confidence REAL NOT NULL DEFAULT 0.7,
  state TEXT NOT NULL DEFAULT 'candidate',
  source TEXT NOT NULL DEFAULT 'manual',
  approvals INTEGER NOT NULL DEFAULT 0,
  rejections INTEGER NOT NULL DEFAULT 0,
  shadow_agreements INTEGER NOT NULL DEFAULT 0,
  shadow_conflicts INTEGER NOT NULL DEFAULT 0,
  proposals INTEGER NOT NULL DEFAULT 1,
  fingerprint TEXT NOT NULL DEFAULT '',
  priority INTEGER NOT NULL DEFAULT 0,
  created_at TEXT NOT NULL,
  updated_at TEXT NOT NULL
))sql",
	R"sql(CREATE TABLE IF NOT EXISTS blackbox_decisions (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  domain TEXT NOT NULL,
  input_json TEXT,
  features_json TEXT,
  output_json TEXT,
  source TEXT NOT NULL,
  rule_id TEXT,
  confidence REAL NOT NULL,
  rationale TEXT NOT NULL,
  status TEXT NOT NULL,
  verdict TEXT,
  shadow_json TEXT,
  created_at TEXT NOT NULL,
  reviewed_at TEXT
))sql",
};

portus::Json parse_rule_json(const std::string& text) {
	portus::JsonParseLimits limits;
	limits.max_depth = kRuleJsonDepth;
	limits.lone_surrogates = portus::JsonLoneSurrogate::keep;
	return portus::Json::parse(text, limits);
}

//古い版 (enabled 列だけで state が無い) の行に state を付ける。enabled 列は残すが、もう見ない
void migrate_rule_states(Database& db) {
	if (has_column(db, "blackbox_rules", "state")) return;
	add_missing_columns(db, "blackbox_rules", {
		{ "state", "TEXT NOT NULL DEFAULT 'candidate'" },
		{ "shadow_agreements", "INTEGER NOT NULL DEFAULT 0" },
		{ "shadow_conflicts", "INTEGER NOT NULL DEFAULT 0" },
		{ "proposals", "INTEGER NOT NULL DEFAULT 1" },
		{ "fingerprint", "TEXT NOT NULL DEFAULT ''" },
	});
	//承認が 3 回以上で有効 → auto、有効 → trial、却下が 3 回以上 → retired、ほかは candidate
	db.exec(R"sql(
      UPDATE blackbox_rules SET state = CASE
        WHEN enabled = 1 AND approvals >= 3 THEN 'auto'
        WHEN enabled = 1 THEN 'trial'
        WHEN rejections >= 3 THEN 'retired'
        ELSE 'candidate'
      END)sql");
}

void fill_missing_fingerprints(Database& db) {
	std::vector<std::pair<std::string, std::string>> fingerprints;	//id → 指紋
	db.prepare("SELECT id, when_json, output_json FROM blackbox_rules WHERE fingerprint = ''").for_each([&](const auto& row) {
		const std::string output = row.column_text(2);
		fingerprints.emplace_back(row.column_text(0),
			blackbox::rule_fingerprint(parse_rule_json(row.column_text(1)), output.empty() ? portus::Json() : parse_rule_json(output)));
	});
	auto update = db.prepare("UPDATE blackbox_rules SET fingerprint = ? WHERE id = ?");
	for (const auto& [id, fingerprint] : fingerprints) update.bind_all(fingerprint, id).run();
}

}

void ensure_blackbox_schema(Database& db) {
	run_statements(db, kCreate);
	migrate_rule_states(db);
	fill_missing_fingerprints(db);
	add_missing_columns(db, "blackbox_decisions", { { "shadow_json", "TEXT" } });
	db.exec("CREATE INDEX IF NOT EXISTS idx_blackbox_rules_domain ON blackbox_rules(domain)");
	db.exec("CREATE INDEX IF NOT EXISTS idx_blackbox_decisions_domain ON blackbox_decisions(domain, created_at)");
}

}
