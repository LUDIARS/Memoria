#見比べ (native/parity/llm.mjs) が使う、部品を直接動かす口。普段は作らない:
#  cmake --build <build> --target memoria-parity-probe
add_executable(memoria-parity-probe EXCLUDE_FROM_ALL main.cpp)
target_link_libraries(memoria-parity-probe PRIVATE memoria_server_core)
memoria_native_target_defaults(memoria-parity-probe)
