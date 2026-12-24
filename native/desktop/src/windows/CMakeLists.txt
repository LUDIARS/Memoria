#memoria-desktop.exe — Win32 と WebView2 に触る所

#--- WebView2 SDK (Microsoft、BSD 3 条項) --------------------------------------------------------------
#NuGet の公式の配布物を、版とハッシュを固定して取得する。静的なローダーなので、配るときに DLL は増えない。画面を描く Runtime は Windows 11 に入っている
#取得済みのものを使うときは -DFETCHCONTENT_SOURCE_DIR_MEMORIA_WEBVIEW2=<nupkg の展開先>
include(FetchContent)
FetchContent_Declare(memoria_webview2
	URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.4258.31/microsoft.web.webview2.1.0.4258.31.nupkg
	URL_HASH SHA256=56f7f4b8bf9aee4b8efefbbdd4f67d5f74ebd1b100ed0806da71bf76af481aa9
	DOWNLOAD_NAME webview2.zip
	SOURCE_SUBDIR memoria-no-build)
FetchContent_MakeAvailable(memoria_webview2)
set(memoria_webview2_arch x64)
if("${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" MATCHES "ARM64")
	set(memoria_webview2_arch arm64)
endif()
add_library(memoria_webview2_sdk INTERFACE)
target_include_directories(memoria_webview2_sdk SYSTEM INTERFACE "${memoria_webview2_SOURCE_DIR}/build/native/include")
target_link_libraries(memoria_webview2_sdk INTERFACE
	"${memoria_webview2_SOURCE_DIR}/build/native/${memoria_webview2_arch}/WebView2LoaderStatic.lib" version)

add_library(memoria_desktop_windows STATIC
	desktop_app.cpp
	login_item.cpp
	main_window.cpp
	quit_console.cpp
	screens.cpp
	server_process.cpp
	server_supervisor.cpp
	single_instance.cpp
	smoke_folder.cpp
	smoke_run.cpp
	system_browser.cpp
	tray_icon.cpp
	user_folder.cpp
	web_page.cpp
	web_page_events.cpp
	web_page_state.cpp
	wide_text.cpp
	windows_error.cpp
)
target_include_directories(memoria_desktop_windows PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(memoria_desktop_windows PUBLIC memoria_desktop_core memoria_webview2_sdk
	advapi32 gdi32 ole32 shcore shell32 user32 ws2_32)
target_compile_definitions(memoria_desktop_windows PUBLIC UNICODE _UNICODE)
memoria_native_target_defaults(memoria_desktop_windows)

#rc の道具は、今いるフォルダから探すことがあるので、絶対パスで書いたものを作る
get_filename_component(MEMORIA_DESKTOP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/../../resources/memoria.ico" ABSOLUTE)
configure_file(memoria-desktop.rc.in "${CMAKE_CURRENT_BINARY_DIR}/memoria-desktop.rc" @ONLY)
add_executable(memoria-desktop WIN32 main.cpp "${CMAKE_CURRENT_BINARY_DIR}/memoria-desktop.rc" memoria-desktop.manifest)
target_link_libraries(memoria-desktop PRIVATE memoria_desktop_windows)
#<build>/desktop に置く (隣の <build>/server の本体を見つける)
set_target_properties(memoria-desktop PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/desktop)
#target_compile_options だと rc の道具にも C++ の旗が渡りうるので、main.cpp にだけ掛ける (ほかの .cpp は上のライブラリにある)
target_link_libraries(memoria-desktop PRIVATE Lorica::boundary)
target_compile_definitions(memoria-desktop PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
	set_source_files_properties(main.cpp PROPERTIES COMPILE_OPTIONS "/W4;/utf-8;/permissive-")
endif()
lorica_harden_target(memoria-desktop)
#ライセンスの写しは、配るときに一緒に付ける
add_custom_command(TARGET memoria-desktop POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:memoria-desktop>/licenses
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "${memoria_webview2_SOURCE_DIR}/LICENSE.txt" $<TARGET_FILE_DIR:memoria-desktop>/licenses/WebView2-LICENSE.txt
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "${memoria_webview2_SOURCE_DIR}/NOTICE.txt" $<TARGET_FILE_DIR:memoria-desktop>/licenses/WebView2-NOTICE.txt
	VERBATIM)

#本物の WebView2 と本体を起こすので、既定では流さない (利用者の PC の環境変数を本体が読んでしまう)。CI の Windows の job でだけ入れる
option(MEMORIA_DESKTOP_SMOKE_TEST "Run memoria-desktop --smoke in ctest (starts memoria-server and WebView2)" OFF)
if(MEMORIA_NATIVE_BUILD_TESTS AND MEMORIA_DESKTOP_SMOKE_TEST)
	add_test(NAME memoria_desktop_smoke COMMAND memoria-desktop --smoke)
	set_tests_properties(memoria_desktop_smoke PROPERTIES TIMEOUT 180)
	add_dependencies(memoria-desktop memoria-server)
endif()
