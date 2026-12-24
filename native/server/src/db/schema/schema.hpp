// Domain: persistence
#pragma once
//memoria.db のスキーマ。表は領域ごとのファイルに分けて持つ (db/schema/<領域>.cpp)
//  - 何度呼んでも同じ結果になる。古い DB には足りない列だけを足す
//  - 表・索引の定義の文は Node 版 (server/db.ts ほか) と 1 文字も変えない (sqlite_schema に残り、見比べに使うため)
#include <lapilli/sqlite.hpp>

namespace memoria::server::db {

using Database = lapilli::sqlite::Database;

void ensure_bookmarks_schema(Database& db);
void ensure_dig_schema(Database& db);
void ensure_browsing_schema(Database& db);
void ensure_activity_schema(Database& db);
void ensure_attendance_schema(Database& db);
void ensure_diary_schema(Database& db);
void ensure_settings_schema(Database& db);
void ensure_dictionary_schema(Database& db);
void ensure_locations_schema(Database& db);
void ensure_transit_schema(Database& db);
void ensure_weather_schema(Database& db);
void ensure_recommendations_schema(Database& db);
void ensure_repo_watch_schema(Database& db);
void ensure_meals_schema(Database& db);
void ensure_tasks_schema(Database& db);
void ensure_notes_schema(Database& db);
void ensure_ai_hub_schema(Database& db);
void ensure_rss_schema(Database& db);
void ensure_task_triage_schema(Database& db);
void ensure_books_schema(Database& db);
void ensure_error_log_schema(Database& db);
void ensure_blackbox_schema(Database& db);
void ensure_clever_search_schema(Database& db);
void ensure_llm_usage_schema(Database& db);
void ensure_line_relay_schema(Database& db);
void ensure_spending_log_schema(Database& db);
void ensure_plugin_framework_schema(Database& db);
void ensure_dev_throughput_schema(Database& db);

//すべてを用意する。横断検索のトリガーはほかの領域の表に張るので、順番に意味がある
void ensure_all_schemas(Database& db);

}
