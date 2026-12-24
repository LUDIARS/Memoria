// Domain: persistence
//横断検索の写しと索引 (server/clever-search/schema.ts)。
//検索の対象になる表へトリガーを張り、本文の写し (clever_search_sources) と全文検索 (trigram) を保つ
#include <stdexcept>
#include <string>
#include <string_view>

#include "db/schema/schema.hpp"

namespace memoria::server::db {

namespace {

//SQL の式。行の名前 (NEW / OLD / src) は "{r}" と書き、使うときに置き換える。値は混ざらない (すべてこのファイルの定数)
struct SourceSpec {
	const char* key;
	const char* table;
	const char* source_type;
	const char* category;
	const char* id;
	const char* title;
	const char* content;
	const char* occurred_at;
	const char* subtype;
};

#define MEMORIA_TEXT(expression) "COALESCE(CAST(" expression " AS TEXT), '')"
#define MEMORIA_JOIN " || char(10) || "

constexpr SourceSpec kSources[] = {
	{ "bookmark", "bookmarks", "bookmark", "knowledge",
		"{r}.id",
		MEMORIA_TEXT("{r}.title"),
		MEMORIA_TEXT("{r}.url") MEMORIA_JOIN MEMORIA_TEXT("{r}.summary") MEMORIA_JOIN MEMORIA_TEXT("{r}.memo") MEMORIA_JOIN MEMORIA_TEXT("(SELECT group_concat(bc.category, ' ') FROM bookmark_categories bc WHERE bc.bookmark_id = {r}.id)"),
		"COALESCE({r}.updated_at, {r}.created_at)",
		"'bookmark'" },
	{ "dig", "dig_sessions", "dig", "knowledge",
		"{r}.id",
		MEMORIA_TEXT("{r}.query"),
		MEMORIA_TEXT("{r}.theme") MEMORIA_JOIN MEMORIA_TEXT("{r}.result_json") MEMORIA_JOIN MEMORIA_TEXT("{r}.preview_json") MEMORIA_JOIN MEMORIA_TEXT("{r}.raw_results_json"),
		"{r}.created_at",
		MEMORIA_TEXT("{r}.status") },
	{ "activity", "activity_events", "activity", "development",
		"{r}.id",
		MEMORIA_TEXT("{r}.kind") MEMORIA_JOIN MEMORIA_TEXT("{r}.source"),
		MEMORIA_TEXT("{r}.content") MEMORIA_JOIN MEMORIA_TEXT("{r}.metadata_json"),
		"{r}.occurred_at",
		MEMORIA_TEXT("{r}.kind") },
	{ "external_chat", "external_chat_messages", "external_chat", "conversation",
		"{r}.id",
		MEMORIA_TEXT("{r}.source") MEMORIA_JOIN MEMORIA_TEXT("{r}.conversation_id") MEMORIA_JOIN MEMORIA_TEXT("{r}.role"),
		MEMORIA_TEXT("{r}.content") MEMORIA_JOIN MEMORIA_TEXT("{r}.metadata_json"),
		"{r}.received_at",
		MEMORIA_TEXT("{r}.source") },
	{ "diary", "diary_entries", "diary", "reflection",
		"{r}.date",
		"'日記 ' || " MEMORIA_TEXT("{r}.date"),
		MEMORIA_TEXT("{r}.summary") MEMORIA_JOIN MEMORIA_TEXT("{r}.work_content") MEMORIA_JOIN MEMORIA_TEXT("{r}.highlights") MEMORIA_JOIN MEMORIA_TEXT("{r}.notes"),
		"COALESCE({r}.updated_at, {r}.date)",
		"'diary'" },
	{ "weekly", "weekly_reports", "weekly_report", "reflection",
		"{r}.week_start",
		"'週報 ' || " MEMORIA_TEXT("{r}.week_start"),
		MEMORIA_TEXT("{r}.summary") MEMORIA_JOIN MEMORIA_TEXT("{r}.github_summary_json"),
		"COALESCE({r}.updated_at, {r}.week_start)",
		"'weekly'" },
	{ "dictionary", "dictionary_entries", "dictionary", "knowledge",
		"{r}.id",
		MEMORIA_TEXT("{r}.term"),
		MEMORIA_TEXT("{r}.definition") MEMORIA_JOIN MEMORIA_TEXT("{r}.notes"),
		"COALESCE({r}.updated_at, {r}.created_at)",
		"'dictionary'" },
	{ "task", "tasks", "task", "action",
		"{r}.id",
		MEMORIA_TEXT("{r}.title"),
		MEMORIA_TEXT("{r}.details") MEMORIA_JOIN MEMORIA_TEXT("{r}.category") MEMORIA_JOIN MEMORIA_TEXT("{r}.status") MEMORIA_JOIN MEMORIA_TEXT("{r}.creator_type"),
		"COALESCE({r}.updated_at, {r}.created_at)",
		MEMORIA_TEXT("{r}.kind") },
	{ "implementation_note", "implementation_notes", "implementation_note", "action",
		"{r}.id",
		MEMORIA_TEXT("{r}.product") MEMORIA_JOIN MEMORIA_TEXT("{r}.title"),
		MEMORIA_TEXT("{r}.good_points") MEMORIA_JOIN MEMORIA_TEXT("{r}.bad_points"),
		"COALESCE({r}.updated_at, {r}.created_at)",
		MEMORIA_TEXT("{r}.product") },
};

#undef MEMORIA_TEXT
#undef MEMORIA_JOIN

constexpr const SourceSpec& kBookmark = kSources[0];

constexpr const char* kInsertHead = R"sql(
    INSERT INTO clever_search_sources (
      source_type, source_id, report_category, title, content, occurred_at, source_subtype
    ))sql";

constexpr const char* kUpsertUpdate = R"sql(
  ON CONFLICT(source_type, source_id) DO UPDATE SET
    report_category = excluded.report_category,
    title = excluded.title,
    content = excluded.content,
    occurred_at = excluded.occurred_at,
    source_subtype = excluded.source_subtype
  WHERE report_category IS NOT excluded.report_category
     OR title IS NOT excluded.title
     OR content IS NOT excluded.content
     OR occurred_at IS NOT excluded.occurred_at
     OR source_subtype IS NOT excluded.source_subtype)sql";

constexpr const char* kCreate = R"sql(
      CREATE TABLE IF NOT EXISTS clever_search_sources (
        id              INTEGER PRIMARY KEY AUTOINCREMENT,
        source_type     TEXT NOT NULL,
        source_id       TEXT NOT NULL,
        report_category TEXT NOT NULL,
        title           TEXT NOT NULL DEFAULT '',
        content         TEXT NOT NULL DEFAULT '',
        occurred_at     TEXT NOT NULL,
        source_subtype  TEXT,
        UNIQUE(source_type, source_id)
      );
      CREATE INDEX IF NOT EXISTS idx_clever_search_sources_category_at
        ON clever_search_sources(report_category, occurred_at DESC);

      CREATE VIRTUAL TABLE IF NOT EXISTS clever_search_fts USING fts5(
        title,
        content,
        content='clever_search_sources',
        content_rowid='id',
        tokenize='trigram'
      );

      CREATE TRIGGER IF NOT EXISTS clever_search_sources_ai
      AFTER INSERT ON clever_search_sources BEGIN
        INSERT INTO clever_search_fts(rowid, title, content)
        VALUES (new.id, new.title, new.content);
      END;

      CREATE TRIGGER IF NOT EXISTS clever_search_sources_ad
      AFTER DELETE ON clever_search_sources BEGIN
        INSERT INTO clever_search_fts(clever_search_fts, rowid, title, content)
        VALUES ('delete', old.id, old.title, old.content);
      END;

      CREATE TRIGGER IF NOT EXISTS clever_search_sources_au
      AFTER UPDATE ON clever_search_sources BEGIN
        INSERT INTO clever_search_fts(clever_search_fts, rowid, title, content)
        VALUES ('delete', old.id, old.title, old.content);
        INSERT INTO clever_search_fts(rowid, title, content)
        VALUES (new.id, new.title, new.content);
      END;

      CREATE TABLE IF NOT EXISTS clever_search_reports (
        id                INTEGER PRIMARY KEY AUTOINCREMENT,
        query             TEXT NOT NULL,
        normalized_query  TEXT NOT NULL,
        total_hits        INTEGER NOT NULL,
        report_json       TEXT NOT NULL,
        search_elapsed_ms INTEGER NOT NULL,
        created_at        TEXT NOT NULL DEFAULT (datetime('now'))
      );
      CREATE INDEX IF NOT EXISTS idx_clever_search_reports_query_created
        ON clever_search_reports(normalized_query, created_at DESC, id DESC);
    )sql";

//メモは Tabula へ移ったので、対象から外してある (写しと、それを引いたレポートも消す)
constexpr const char* kDropRetired = R"sql(
    DROP TRIGGER IF EXISTS clever_search_bookmark_category_ai;
    DROP TRIGGER IF EXISTS clever_search_bookmark_category_au;
    DROP TRIGGER IF EXISTS clever_search_bookmark_category_ad;
    DROP TRIGGER IF EXISTS clever_search_note_ai;
    DROP TRIGGER IF EXISTS clever_search_note_au;
    DROP TRIGGER IF EXISTS clever_search_note_ad;
    DELETE FROM clever_search_sources WHERE source_type = 'note';
    DELETE FROM clever_search_reports WHERE EXISTS (
      SELECT 1 FROM json_tree(clever_search_reports.report_json)
      WHERE key = 'sourceType' AND value = 'note'
    );
    DROP TRIGGER IF EXISTS clever_search_note_block_ai;
    DROP TRIGGER IF EXISTS clever_search_note_block_au;
    DROP TRIGGER IF EXISTS clever_search_note_block_ad;
)sql";

std::string for_row(std::string_view expression, std::string_view row) {
	std::string out;
	std::size_t at = 0;
	for (;;) {
		const std::size_t hit = expression.find("{r}", at);
		out.append(expression.substr(at, hit == std::string_view::npos ? hit : hit - at));
		if (hit == std::string_view::npos) return out;
		out.append(row);
		at = hit + 3;
	}
}

std::string id_text(const SourceSpec& spec, std::string_view row) {
	return "CAST(" + for_row(spec.id, row) + " AS TEXT)";
}

std::string values_for(const SourceSpec& spec, std::string_view row) {
	const std::string separator = ",\n      ";
	std::string out = "'" + std::string(spec.source_type) + "'";
	out += separator + id_text(spec, row);
	out += separator + "'" + spec.category + "'";
	out += separator + for_row(spec.title, row);
	out += separator + for_row(spec.content, row);
	out += separator + "COALESCE(" + for_row(spec.occurred_at, row) + ", '')";
	out += separator + for_row(spec.subtype, row);
	return out;
}

std::string upsert_row_sql(const SourceSpec& spec, std::string_view row) {
	return std::string(kInsertHead) + " VALUES (\n      " + values_for(spec, row) + "\n    )" + kUpsertUpdate + ";";
}

//主キーが書き換わったときに、前の番号の写しを消す
std::string delete_previous_sql(const SourceSpec& spec) {
	const std::string previous = id_text(spec, "OLD");
	return std::string("\n    DELETE FROM clever_search_sources\n     WHERE source_type = '") + spec.source_type
		+ "'\n       AND source_id = " + previous
		+ "\n       AND " + previous + " IS NOT " + id_text(spec, "NEW") + ";";
}

//元の表から写しを作り直す。condition は WHERE の中身 (UPSERT の構文の都合で省けない)
std::string select_upsert_sql(const SourceSpec& spec, const std::string& condition) {
	return std::string(kInsertHead) + "\n    SELECT " + values_for(spec, "src") + "\n      FROM " + spec.table
		+ " src\n     WHERE " + condition + "\n    " + kUpsertUpdate + ";";
}

std::string refresh_one_sql(const SourceSpec& spec, const std::string& id_expression) {
	return select_upsert_sql(spec, id_text(spec, "src") + " = CAST(" + id_expression + " AS TEXT)");
}

void create_trigger(Database& db, const std::string& name, const std::string& event, const std::string& body) {
	db.exec("DROP TRIGGER IF EXISTS " + name);
	db.exec("CREATE TRIGGER " + name + "\n    AFTER " + event + "\n    BEGIN\n      " + body + "\n    END");
}

void ensure_source_triggers(Database& db, const SourceSpec& spec) {
	const std::string name = std::string("clever_search_") + spec.key;
	const std::string on = std::string(" ON ") + spec.table;
	create_trigger(db, name + "_ai", "INSERT" + on, upsert_row_sql(spec, "NEW"));
	create_trigger(db, name + "_au", "UPDATE" + on, delete_previous_sql(spec) + "\n      " + upsert_row_sql(spec, "NEW"));
	create_trigger(db, name + "_ad", "DELETE" + on,
		std::string("DELETE FROM clever_search_sources\n       WHERE source_type = '") + spec.source_type
			+ "'\n         AND source_id = " + id_text(spec, "OLD") + ";");
}

//しおりの分類は別の表にあるので、分類が変わったときもしおりの写しを作り直す
void ensure_bookmark_category_triggers(Database& db) {
	const std::string on = " ON bookmark_categories";
	create_trigger(db, "clever_search_bookmark_category_ai", "INSERT" + on, refresh_one_sql(kBookmark, "NEW.bookmark_id"));
	create_trigger(db, "clever_search_bookmark_category_au", "UPDATE" + on,
		refresh_one_sql(kBookmark, "OLD.bookmark_id") + "\n      " + refresh_one_sql(kBookmark, "NEW.bookmark_id"));
	create_trigger(db, "clever_search_bookmark_category_ad", "DELETE" + on, refresh_one_sql(kBookmark, "OLD.bookmark_id"));
}

void seed_when_empty(Database& db) {
	if (db.prepare("SELECT 1 FROM clever_search_sources LIMIT 1").first([](const auto& row) { return row.column_int64(0); })) return;
	for (const SourceSpec& spec : kSources) db.exec(select_upsert_sql(spec, "1"));
}

}

void ensure_clever_search_schema(Database& db) {
	try {
		lapilli::sqlite::Transaction tx(db, lapilli::sqlite::TransactionMode::deferred);
		db.exec(kCreate);
		for (const SourceSpec& spec : kSources) ensure_source_triggers(db, spec);
		db.exec(kDropRetired);
		ensure_bookmark_category_triggers(db);
		seed_when_empty(db);
		tx.commit();
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string("clever search index initialization failed: ") + error.what());
	}
}

}
