// Domain: plugin-framework
#pragma once
//MCP (JSON-RPC 2.0) の 1 通ごとの受け答え。届け方 (標準入出力) は知らない
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "memoria_client.hpp"

namespace memoria::mcp {

struct Call {
	portus::Json id;			//文字列か整数
	std::string method;
	portus::Json params;		//無ければ null
};

//答えの要る頼みごとなら Call。通知・相手からの答え・読めない文なら nullopt (答えない)
[[nodiscard]] std::optional<Call> read_call(std::string_view line);

//本体への通信を待つか。待たないものは、ほかの頼みごとの途中でもすぐ答えられる
[[nodiscard]] bool needs_memoria(const Call& call);

//答えの 1 通 (改行は付けない)。失敗も答えになるので、例外は投げない
[[nodiscard]] std::string answer(const MemoriaClient& memoria, const Call& call);

}
