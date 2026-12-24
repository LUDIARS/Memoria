// Domain: plugin-framework
#pragma once
//標準入力から 1 行ずつ頼みごとを読み、標準出力へ答えを書く (MCP の stdio)
#include <iosfwd>

#include "memoria_client.hpp"

namespace memoria::mcp {

//入力が閉じ、受けた頼みごとに全部答えるまで戻らない
void serve_stdio(const MemoriaClient& memoria, std::istream& input, std::ostream& output);

}
