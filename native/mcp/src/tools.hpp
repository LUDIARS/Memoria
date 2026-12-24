// Domain: plugin-framework
#pragma once
//MCP の相手 (Claude Code など) が使える道具。中身はどれも Memoria の本体への要求
#include <functional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "arguments.hpp"
#include "memoria_client.hpp"

namespace memoria::mcp {

struct Tool {
	std::string name;
	std::string title;
	std::string description;
	std::vector<Argument> arguments;
	//引数は決まりを通ったもの。返した値が、そのまま相手への答えになる。失敗は std::exception
	std::function<portus::Json(const MemoriaClient&, const portus::Json& arguments)> run;
};

[[nodiscard]] const std::vector<Tool>& all_tools();

}
