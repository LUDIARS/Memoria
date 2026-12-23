#memoria-server — server/ (Node) の本体の C++ 版。計画は spec/plan/cpp-port.md

#main() 以外はすべて静的ライブラリに入れる (テストが同じコードをリンクできるように)
add_library(memoria_server_core STATIC
	src/blackbox/fingerprint.cpp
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
)
target_include_directories(memoria_server_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(memoria_server_core PUBLIC memoria_shared portus::portus lapilli::sqlite)
memoria_native_target_defaults(memoria_server_core)

add_executable(memoria-server src/main.cpp)
target_link_libraries(memoria-server PRIVATE memoria_server_core)
memoria_native_target_defaults(memoria-server)

if(MEMORIA_NATIVE_BUILD_TESTS)
	add_executable(memoria_server_tests
		tests/blackbox_fingerprint_test.cpp
		tests/clever_search_schema_test.cpp
		tests/schema_migration_test.cpp
	)
	target_link_libraries(memoria_server_tests PRIVATE memoria_server_core memoria_test_support)
	memoria_native_target_defaults(memoria_server_tests)
	add_test(NAME memoria_server_tests COMMAND memoria_server_tests)
endif()
