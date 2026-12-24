#memoria-desktop — desktop/ (Electron) の C++ 版。Win32 の窓に WebView2 で本体の画面を出す (Windows だけ。spec/plan/cpp-port.md 5.1)

#OS に触らない判断は、どの OS でも作って確かめる
add_library(memoria_desktop_core STATIC
	src/launch_options.cpp
	src/login_command.cpp
	src/own_server.cpp
	src/page_address.cpp
	src/page_bridge.cpp
	src/server_layout.cpp
	src/window_notice.cpp
	src/window_placement.cpp
)
target_include_directories(memoria_desktop_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
#memoria_server_core からは wifi/ (いまの WiFi を調べる) だけを使う
target_link_libraries(memoria_desktop_core PUBLIC memoria_server_core memoria_shared portus::portus)
memoria_native_target_defaults(memoria_desktop_core)

if(MEMORIA_NATIVE_BUILD_TESTS)
	add_executable(memoria_desktop_tests
		tests/address_test.cpp
		tests/bridge_test.cpp
		tests/server_test.cpp
		tests/window_placement_test.cpp
	)
	target_link_libraries(memoria_desktop_tests PRIVATE memoria_desktop_core memoria_test_support)
	memoria_native_target_defaults(memoria_desktop_tests)
	add_test(NAME memoria_desktop_tests COMMAND memoria_desktop_tests)
endif()

if(WIN32)
	add_subdirectory(src/windows)
endif()
