// Domain: plugin-framework
//答えは native/parity/mcp.mjs で Node 版と比べる。ここは、答えない文と、わざと変えた所
#include "protocol.hpp"

#include <sstream>
#include <string>

#include "stdio_server.hpp"
#include "test.hpp"

using namespace memoria::mcp;

namespace {

const MemoriaClient kNowhere("http://127.0.0.1:9/");

std::string reply_to(const std::string& line) {
	const std::optional<Call> call = read_call(line);
	return call ? answer(kNowhere, *call) : "(no reply)";
}

}

TEST(mcp_silence, "MCP: 通知・答え・読めない文には答えない") {
	CHECK_STR(reply_to(R"({"jsonrpc":"2.0","method":"notifications/initialized"})"), "(no reply)");
	CHECK_STR(reply_to(R"({"jsonrpc":"2.0","id":1,"result":{}})"), "(no reply)");
	CHECK_STR(reply_to(R"({"id":1,"method":"ping"})"), "(no reply)");
	CHECK_STR(reply_to(R"({"jsonrpc":"2.0","id":null,"method":"ping"})"), "(no reply)");
	CHECK_STR(reply_to(R"([{"jsonrpc":"2.0","id":1,"method":"ping"}])"), "(no reply)");
	CHECK_STR(reply_to("{"), "(no reply)");
	CHECK_STR(reply_to(R"({"jsonrpc":"2.0","id":"a","method":"ping"})"), R"({"result":{},"jsonrpc":"2.0","id":"a"})");
}

TEST(mcp_bad_params, "MCP: 引数の形が違う頼みごとは、-32602 で断る") {
	CHECK_STR(reply_to(R"({"jsonrpc":"2.0","id":1,"method":"tools/call"})"), R"({"jsonrpc":"2.0","id":1,"error":{"code":-32602,"message":"MCP error -32602: name is required"}})");
	CHECK(reply_to(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"list_tasks","arguments":[]}})").find("-32602") != std::string::npos);
	CHECK(reply_to(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})").find("-32602") != std::string::npos);
}

TEST(mcp_backend_down, "MCP: 本体につながらなければ、道具は失敗の答えを返す") {
	CHECK(reply_to(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"list_categories","arguments":{}}})").find("\"isError\":true") != std::string::npos);
	CHECK(reply_to(R"({"jsonrpc":"2.0","id":1,"method":"resources/read","params":{"uri":"memoria://bookmark/1"}})").find("-32603") != std::string::npos);
}

TEST(mcp_byte_order_mark, "MCP: 最初の行の頭に BOM が付いていても答える (PowerShell 5.1 が付ける)") {
	std::istringstream input("\xEF\xBB\xBF{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}\r\n");
	std::ostringstream output;
	serve_stdio(kNowhere, input, output);
	CHECK_STR(output.str(), "{\"result\":{},\"jsonrpc\":\"2.0\",\"id\":1}\n");
}

TEST(mcp_stdio, "MCP: 長すぎる行だけを捨て、入力が閉じる前に受けたものには全部答える") {
	std::istringstream input(std::string(11 * 1024 * 1024, 'x') + "\n{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"x\"}}\r\n{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"ping\"}");
	std::ostringstream output;
	serve_stdio(kNowhere, input, output);
	CHECK_STR(output.str(), "{\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"MCP error -32602: Tool x not found\"}],\"isError\":true},\"jsonrpc\":\"2.0\",\"id\":1}\n");
}
