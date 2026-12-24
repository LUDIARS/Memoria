#memoria-mcp — mcp-server/ (MCP) と server/hooks/ (Claude Code・Codex・git のフック) の C++ 版

#main() 以外はすべて静的ライブラリに入れる (テストが同じコードをリンクできるように)
add_library(memoria_mcp_core STATIC
	src/arguments.cpp
	src/hooks/activity_post.cpp
	src/hooks/commit_event.cpp
	src/hooks/computer.cpp
	src/hooks/install.cpp
	src/hooks/prompt_event.cpp
	src/memoria_client.cpp
	src/protocol.cpp
	src/resources.cpp
	src/stdio_server.cpp
	src/tools.cpp
)
target_include_directories(memoria_mcp_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
#memoria_server_core からは js/ (JavaScript と同じ数え方と書き方) だけを使う
target_link_libraries(memoria_mcp_core PUBLIC memoria_server_core memoria_shared portus::portus Lapilli::core)
memoria_native_target_defaults(memoria_mcp_core)

add_executable(memoria-mcp src/main.cpp)
target_link_libraries(memoria-mcp PRIVATE memoria_mcp_core)
memoria_native_target_defaults(memoria-mcp)

if(MEMORIA_NATIVE_BUILD_TESTS)
	add_executable(memoria_mcp_tests
		tests/hooks_test.cpp
		tests/protocol_test.cpp
	)
	target_link_libraries(memoria_mcp_tests PRIVATE memoria_mcp_core memoria_test_support)
	memoria_native_target_defaults(memoria_mcp_tests)
	add_test(NAME memoria_mcp_tests COMMAND memoria_mcp_tests)
endif()
