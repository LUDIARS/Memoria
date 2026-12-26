#Memoria のネイティブ (native/) の依存をそろえる。方針は spec/plan/cpp-port.md の 3 章
#  - Lorica / Portus / Lapilli / Celeritas はリポの submodule (lib/*。commit は gitlink で固定)
#  - SQLite は Node 版 (better-sqlite3 13.0.3) が同梱しているものと同じ実体を、ハッシュ固定で取得して静的リンクする
#    取得済みのものを使うときは -DFETCHCONTENT_SOURCE_DIR_MEMORIA_SQLITE=<better-sqlite3 の展開先>
include_guard(GLOBAL)
include(FetchContent)

get_filename_component(MEMORIA_LIB_DIR "${CMAKE_CURRENT_LIST_DIR}/../../lib" ABSOLUTE)
#別の checkout を使うときは上書きする
set(MEMORIA_LORICA_DIR "${MEMORIA_LIB_DIR}/lorica" CACHE PATH "Path to a Lorica checkout (default: the lib/lorica submodule)")
set(MEMORIA_PORTUS_DIR "${MEMORIA_LIB_DIR}/portus" CACHE PATH "Path to a Portus checkout (default: the lib/portus submodule)")
set(MEMORIA_LAPILLI_DIR "${MEMORIA_LIB_DIR}/lapilli" CACHE PATH "Path to a Lapilli checkout (default: the lib/lapilli submodule)")
set(MEMORIA_CELERITAS_DIR "${MEMORIA_LIB_DIR}/celeritas" CACHE PATH "Path to a Celeritas checkout (default: the lib/celeritas submodule)")

#未初期化のサブモジュールは空のディレクトリとして残るので、中身の CMakeLists.txt で確かめる
foreach(dep_check IN ITEMS "MEMORIA_LORICA_DIR;CMakeLists.txt" "MEMORIA_PORTUS_DIR;cpp/CMakeLists.txt" "MEMORIA_LAPILLI_DIR;cpp/sqlite/CMakeLists.txt" "MEMORIA_LAPILLI_DIR;native/CMakeLists.txt" "MEMORIA_CELERITAS_DIR;CMakeLists.txt")
	list(GET dep_check 0 dep_var)
	list(GET dep_check 1 dep_file)
	if(NOT EXISTS "${${dep_var}}/${dep_file}")
		message(FATAL_ERROR
			"${dep_var} (${${dep_var}}) has no ${dep_file}.\n"
			"Run `git submodule update --init lib/portus lib/lapilli lib/lorica lib/celeritas` in the Memoria repository, "
			"or pass -D${dep_var}=<checkout>.")
	endif()
endforeach()

#--- Lorica ----------------------------------------------------------------------------------------
set(LORICA_BUILD_PROTECTION OFF CACHE BOOL "" FORCE)
set(LORICA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
#Celeritas が、契約の実行時 (Lorica::contracts、共有ライブラリ) を使う
set(LORICA_BUILD_CONTRACTS ON CACHE BOOL "" FORCE)
#Portus は find_package(Lorica CONFIG) で探す。インストールせずに submodule を使うため、
#find_package を FetchContent (取得なし、SOURCE_DIR) に向ける
FetchContent_Declare(Lorica SOURCE_DIR "${MEMORIA_LORICA_DIR}" OVERRIDE_FIND_PACKAGE)
FetchContent_MakeAvailable(Lorica)

#--- SQLite 3.53.4 ----------------------------------------------------------------------------------
#server/package-lock.json の better-sqlite3 (13.0.3) の配布物から取り出す (Genius / Discutere と同じ取得物)
FetchContent_Declare(memoria_sqlite
	URL https://registry.npmjs.org/better-sqlite3/-/better-sqlite3-13.0.3.tgz
	URL_HASH SHA256=77e0513dc1a469fb3bceec4c7fb5ad3f403109787eda05be047ec17fd56868cb
	SOURCE_SUBDIR memoria-no-build)
FetchContent_MakeAvailable(memoria_sqlite)
#コンパイル定義は better-sqlite3 と同じ (Node 版と同じ振る舞い)。拡張は読み込まないので口を閉じる
add_library(memoria_sqlite STATIC "${memoria_sqlite_SOURCE_DIR}/deps/sqlite3/sqlite3.c")
target_include_directories(memoria_sqlite SYSTEM PUBLIC "${memoria_sqlite_SOURCE_DIR}/deps/sqlite3")
target_compile_definitions(memoria_sqlite PRIVATE
	HAVE_INT16_T=1 HAVE_INT32_T=1 HAVE_INT8_T=1 HAVE_STDINT_H=1 HAVE_UINT16_T=1 HAVE_UINT32_T=1 HAVE_UINT8_T=1
	SQLITE_DEFAULT_CACHE_SIZE=-16000 SQLITE_DEFAULT_FOREIGN_KEYS=1 SQLITE_DEFAULT_MEMSTATUS=0
	SQLITE_DEFAULT_WAL_SYNCHRONOUS=1 SQLITE_DQS=0 SQLITE_ENABLE_COLUMN_METADATA SQLITE_ENABLE_DBSTAT_VTAB
	SQLITE_ENABLE_DESERIALIZE SQLITE_ENABLE_FTS3 SQLITE_ENABLE_FTS3_PARENTHESIS SQLITE_ENABLE_FTS4
	SQLITE_ENABLE_FTS5 SQLITE_ENABLE_GEOPOLY SQLITE_ENABLE_JSON1 SQLITE_ENABLE_MATH_FUNCTIONS
	SQLITE_ENABLE_PERCENTILE SQLITE_ENABLE_RTREE SQLITE_ENABLE_STAT4 SQLITE_ENABLE_UPDATE_DELETE_LIMIT
	SQLITE_LIKE_DOESNT_MATCH_BLOBS SQLITE_OMIT_DEPRECATED SQLITE_OMIT_PROGRESS_CALLBACK SQLITE_OMIT_SHARED_CACHE
	SQLITE_OMIT_TCL_VARIABLE SQLITE_SOUNDEX SQLITE_THREADSAFE=2 SQLITE_TRACE_SIZE_LIMIT=32 SQLITE_USE_URI=0
	SQLITE_OMIT_LOAD_EXTENSION)
if(MSVC)
	target_compile_options(memoria_sqlite PRIVATE /w)
else()
	#第三者の C なので警告は見ない (直すのは上流)。守り (lorica_harden_target) は掛ける
	target_compile_options(memoria_sqlite PRIVATE -w)
	target_link_libraries(memoria_sqlite PUBLIC m)
endif()
find_package(Threads REQUIRED)
target_link_libraries(memoria_sqlite PUBLIC Threads::Threads)
lorica_harden_target(memoria_sqlite)
add_library(SQLite::SQLite3 ALIAS memoria_sqlite)

#--- Lapilli cpp/sqlite (prepared statement と bind だけの薄いラッパー) ----------------------------------
#Lapilli は find_package(SQLite3) でシステムの SQLite を探す。上のものを使わせるため、
#find_package を空の FetchContent に向ける (ターゲット SQLite::SQLite3 はすでにある)
file(WRITE "${CMAKE_BINARY_DIR}/_memoria_sqlite3_pkg/CMakeLists.txt"
	"# SQLite3 は MemoriaDependencies.cmake の memoria_sqlite (SQLite::SQLite3) を使う。ここでは何もしない\n")
FetchContent_Declare(SQLite3 SOURCE_DIR "${CMAKE_BINARY_DIR}/_memoria_sqlite3_pkg" OVERRIDE_FIND_PACKAGE)
FetchContent_MakeAvailable(SQLite3)
set(LAPILLI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LAPILLI_LORICA_DIR "${MEMORIA_LORICA_DIR}" CACHE PATH "Forwarded from MEMORIA_LORICA_DIR" FORCE)
add_subdirectory("${MEMORIA_LAPILLI_DIR}/cpp/sqlite" "${CMAKE_BINARY_DIR}/_deps/lapilli_sqlite" EXCLUDE_FROM_ALL)

#--- Lapilli native (子プロセス、CLI を 1 回だけ起こす決まり、URL の解釈) ------------------------------------------------
#使うのは core と one_shot だけ。HTTP・WebSocket・暗号は Portus にあるので、Boost を取り込む net と crypto は作らない。
#中で使う nlohmann/json 3.11.3 は Lapilli が版とハッシュを固定して取得する (Memoria のコードからは使わない。JSON は portus::Json)
set(LAPILLI_NATIVE_CRYPTO OFF CACHE BOOL "" FORCE)
set(LAPILLI_NATIVE_NET OFF CACHE BOOL "" FORCE)
set(LAPILLI_NATIVE_ONE_SHOT ON CACHE BOOL "" FORCE)
set(LAPILLI_NATIVE_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${MEMORIA_LAPILLI_DIR}/native" "${CMAKE_BINARY_DIR}/_deps/lapilli_native" EXCLUDE_FROM_ALL)

#--- Portus -----------------------------------------------------------------------------------------
#Portus のテストと例は作らない (ctest に他リポのテストを混ぜない)。PostgreSQL の層も使わない
find_package(OpenSSL 3.0 REQUIRED)
set(PORTUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PORTUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(PORTUS_WITH_POSTGRES OFF CACHE STRING "" FORCE)
add_subdirectory("${MEMORIA_PORTUS_DIR}/cpp" "${CMAKE_BINARY_DIR}/_deps/portus" EXCLUDE_FROM_ALL)

#--- Celeritas (サービスどうしの通信) ------------------------------------------------------------------
#上の Lorica と Portus をそのまま使う
set(CELERITAS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CELERITAS_BUILD_BENCH OFF CACHE BOOL "" FORCE)
set(CELERITAS_BUILD_FUZZERS OFF CACHE BOOL "" FORCE)
add_subdirectory("${MEMORIA_CELERITAS_DIR}" "${CMAKE_BINARY_DIR}/_deps/celeritas" EXCLUDE_FROM_ALL)
#見出しは Celeritas 自身の警告の決まりで書かれているので、こちらの警告を当てない
set_property(TARGET celeritas PROPERTY INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:celeritas,INTERFACE_INCLUDE_DIRECTORIES>")
