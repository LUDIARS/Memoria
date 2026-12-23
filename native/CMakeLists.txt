#Memoria のネイティブ (C++23) のプロセス群。Node のプロセスを置き換えるための置き場 (計画は spec/plan/cpp-port.md)
#  cmake -S native -B <build> && cmake --build <build> && ctest --test-dir <build>
cmake_minimum_required(VERSION 3.24)
project(memoria_native VERSION 0.1.0 LANGUAGES C CXX)

#Portus が C++23 を要るので揃える
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
if(PROJECT_IS_TOP_LEVEL)
	set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

#自分がトップのときだけテストを既定で作る (取り込む側のビルドにテストを混ぜない)
option(MEMORIA_NATIVE_BUILD_TESTS "Build the Memoria native tests" ${PROJECT_IS_TOP_LEVEL})
option(MEMORIA_NATIVE_WARNINGS_AS_ERRORS "Treat compiler warnings in Memoria sources as errors" OFF)

include(cmake/MemoriaDependencies.cmake)

if(MEMORIA_NATIVE_BUILD_TESTS)
	enable_testing()
endif()

#Memoria のターゲットに共通の警告と守り。浮動小数の縮約 (FMA) を止めて、Node (V8) と同じ順序・丸めで計算させる
function(memoria_native_target_defaults target)
	target_link_libraries(${target} PRIVATE Lorica::boundary)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive- /fp:precise)
		target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
		if(MEMORIA_NATIVE_WARNINGS_AS_ERRORS)
			target_compile_options(${target} PRIVATE /WX)
		endif()
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -ffp-contract=off)
		if(MEMORIA_NATIVE_WARNINGS_AS_ERRORS)
			target_compile_options(${target} PRIVATE -Werror)
		endif()
	endif()
	lorica_harden_target(${target})
endfunction()

add_subdirectory(shared)
if(MEMORIA_NATIVE_BUILD_TESTS)
	add_subdirectory(testing)
endif()
add_subdirectory(owntracks)
add_subdirectory(server)
add_subdirectory(parity/probe)
