#memoria-server — server/ (Node) の本体の C++ 版。計画は spec/plan/cpp-port.md

#main() 以外はすべて静的ライブラリに入れる (テストが同じコードをリンクできるように)
add_library(memoria_server_core STATIC
	src/app.cpp
	src/attendance/routes.cpp
	src/blackbox/fingerprint.cpp
	src/config.cpp
	src/db/json_row.cpp
	src/db/open.cpp
	src/db/schema/activity.cpp
	src/db/schema/ai_hub.cpp
	src/db/schema/attendance.cpp
	src/db/schema/blackbox.cpp
	src/db/schema/bookmarks.cpp
	src/db/schema/books.cpp
	src/db/schema/browsing.cpp
	src/db/schema/clever_search.cpp
	src/db/schema/dev_throughput.cpp
	src/db/schema/diary.cpp
	src/db/schema/dictionary.cpp
	src/db/schema/dig.cpp
	src/db/schema/error_log.cpp
	src/db/schema/line_relay.cpp
	src/db/schema/llm_usage.cpp
	src/db/schema/locations.cpp
	src/db/schema/meals.cpp
	src/db/schema/notes.cpp
	src/db/schema/plugins.cpp
	src/db/schema/recommendations.cpp
	src/db/schema/repo_watch.cpp
	src/db/schema/rss.cpp
	src/db/schema/schema.cpp
	src/db/schema/settings.cpp
	src/db/schema/spending_log.cpp
	src/db/schema/statements.cpp
	src/db/schema/task_triage.cpp
	src/db/schema/tasks.cpp
	src/db/schema/transit.cpp
	src/db/schema/weather.cpp
	src/error_log/routes.cpp
	src/error_log/store.cpp
	src/extension_rules/rules.cpp
	src/health/resident_memory.cpp
	src/health/routes.cpp
	src/health/service_version.cpp
	src/http/machine_names.cpp
	src/http/middleware.cpp
	src/http/reply.cpp
	src/http/request.cpp
	src/http/request_path.cpp
	src/http/route_table.cpp
	src/http/same_machine.cpp
	src/http/scoped_access.cpp
	src/implementation_notes/routes.cpp
	src/jobs/fifo_queue.cpp
	src/jobs/queues.cpp
	src/jobs/requests.cpp
	src/jobs/routes.cpp
	src/js/coerce.cpp
	src/js/local_time.cpp
	src/js/text.cpp
	src/llm/catalog.cpp
	src/llm/chat_api.cpp
	src/llm/codex_events.cpp
	src/llm/concordia_forward.cpp
	src/llm/llm_config.cpp
	src/llm/personal_settings.cpp
	src/llm/routes.cpp
	src/llm/run_cli.cpp
	src/llm/runner.cpp
	src/llm/text_summary.cpp
	src/push/subscriptions.cpp
	src/roadmap/aggregate.cpp
	src/roadmap/public_goals.cpp
	src/roadmap/routes.cpp
	src/runtime/temp_dir.cpp
	src/settings/ingest_key.cpp
	src/settings/maps_key.cpp
	src/settings/privacy.cpp
	src/settings/routes.cpp
	src/settings/setup_docs.cpp
	src/settings/store.cpp
	src/staleness/routes.cpp
	src/static_ui/routes.cpp
)
target_include_directories(memoria_server_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(memoria_server_core PUBLIC memoria_shared portus::portus lapilli::sqlite Lapilli::core Lapilli::one_shot)
if(WIN32)
	target_link_libraries(memoria_server_core PRIVATE ws2_32 iphlpapi psapi)
endif()
memoria_native_target_defaults(memoria_server_core)

add_executable(memoria-server src/main.cpp)
target_link_libraries(memoria-server PRIVATE memoria_server_core)
memoria_native_target_defaults(memoria-server)

if(MEMORIA_NATIVE_BUILD_TESTS)
	add_executable(memoria_server_tests
		tests/blackbox_fingerprint_test.cpp
		tests/clever_search_schema_test.cpp
		tests/config_test.cpp
		tests/error_log_test.cpp
		tests/fifo_queue_test.cpp
		tests/js_coerce_test.cpp
		tests/llm_config_test.cpp
		tests/llm_runner_test.cpp
		tests/maps_key_test.cpp
		tests/request_path_test.cpp
		tests/same_machine_test.cpp
		tests/schema_migration_test.cpp
		tests/scoped_access_test.cpp
	)
	target_link_libraries(memoria_server_tests PRIVATE memoria_server_core memoria_test_support)
	memoria_native_target_defaults(memoria_server_tests)
	add_test(NAME memoria_server_tests COMMAND memoria_server_tests)
endif()
