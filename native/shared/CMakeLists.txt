#memoria_shared — native/ の実行ファイルが共に使う小さな部品 (domain の知識は置かない)
add_library(memoria_shared STATIC
	src/env.cpp
	src/file_text.cpp
	src/path_text.cpp
	src/program_path.cpp
)
target_include_directories(memoria_shared PUBLIC include)
target_link_libraries(memoria_shared PUBLIC portus::portus)
memoria_native_target_defaults(memoria_shared)
