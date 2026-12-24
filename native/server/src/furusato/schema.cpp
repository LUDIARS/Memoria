// Domain: furusato-gifts
#include "furusato/schema.hpp"

#include "db/schema/statements.hpp"

namespace memoria::server::furusato {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_settings (
      id INTEGER PRIMARY KEY CHECK (id = 1),
      annual_income_yen INTEGER NOT NULL DEFAULT 0,
      marital_status TEXT NOT NULL DEFAULT 'single',
      dependents_general INTEGER NOT NULL DEFAULT 0,
      dependents_specific INTEGER NOT NULL DEFAULT 0,
      social_insurance_rate REAL NOT NULL DEFAULT 0.15,
      other_deductions_yen INTEGER NOT NULL DEFAULT 0,
      updated_at TEXT NOT NULL
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_gifts (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      year INTEGER NOT NULL,
      municipality TEXT NOT NULL,
      product_name TEXT NOT NULL,
      category TEXT,
      amount_yen INTEGER NOT NULL,
      donated_at TEXT,
      expected_ship_start TEXT,
      expected_ship_end TEXT,
      arrived_at TEXT,
      notified_at TEXT,
      reminded_at TEXT,
      source_url TEXT,
      image_url TEXT,
      memo TEXT,
      created_at TEXT NOT NULL,
      updated_at TEXT NOT NULL
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_furusato_gifts_year ON plugin_furusato_nozei_gifts(year);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_furusato_gifts_arrival ON plugin_furusato_nozei_gifts(arrived_at, expected_ship_start);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_bookmarks (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      site TEXT,
      municipality TEXT,
      product_name TEXT NOT NULL,
      amount_yen INTEGER,
      url TEXT NOT NULL,
      image_url TEXT,
      category TEXT,
      memo TEXT,
      status TEXT NOT NULL DEFAULT 'watching',
      created_at TEXT NOT NULL,
      converted_gift_id INTEGER
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_furusato_bookmarks_status ON plugin_furusato_nozei_bookmarks(status);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_suggestions (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      year INTEGER NOT NULL,
      body_md TEXT NOT NULL,
      created_at TEXT NOT NULL
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_furusato_suggestions_year ON plugin_furusato_nozei_suggestions(year);)sql",
};

}

void ensure_schema(db::Database& db) {
	db::run_statements(db, kCreate);
}

}
