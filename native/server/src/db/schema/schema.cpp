// Domain: persistence
#include "db/schema/schema.hpp"

namespace memoria::server::db {

void ensure_all_schemas(Database& db) {
	ensure_bookmarks_schema(db);
	ensure_dig_schema(db);
	ensure_browsing_schema(db);
	ensure_activity_schema(db);
	ensure_attendance_schema(db);
	ensure_diary_schema(db);
	ensure_settings_schema(db);
	ensure_dictionary_schema(db);
	ensure_locations_schema(db);
	ensure_transit_schema(db);
	ensure_weather_schema(db);
	ensure_recommendations_schema(db);
	ensure_repo_watch_schema(db);
	ensure_meals_schema(db);
	ensure_tasks_schema(db);
	ensure_notes_schema(db);
	ensure_ai_hub_schema(db);
	ensure_rss_schema(db);
	ensure_task_triage_schema(db);
	ensure_books_schema(db);
	ensure_error_log_schema(db);
	ensure_blackbox_schema(db);
	ensure_clever_search_schema(db);
	ensure_llm_usage_schema(db);
	ensure_line_relay_schema(db);
	ensure_spending_log_schema(db);
	ensure_plugin_framework_schema(db);
	ensure_dev_throughput_schema(db);
}

}
