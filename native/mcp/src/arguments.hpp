// Domain: plugin-framework
#pragma once
//道具 (tool) の引数の決まり。1 つの表から、相手に見せる JSON Schema と、届いた値の確かめの両方を作る
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::mcp {

enum class ArgumentType { text, web_address, integer, boolean, object };

struct Argument {
	std::string name;
	ArgumentType type = ArgumentType::text;
	bool is_required = false;
	bool must_not_be_empty = false;			//text
	std::optional<int> max{};				//integer。最小はいつも 1
	std::vector<std::string> choices{};		//text
	std::string description{};
};

//"inputSchema"
[[nodiscard]] portus::Json schema_of(const std::vector<Argument>& arguments);

//決まりに合わない所を 1 行ずつ並べた文 (Node 版の部品 zod 3 と同じ)。無ければ空。given は無ければ nullptr
[[nodiscard]] std::string find_problems(const std::vector<Argument>& arguments, const portus::Json* given);

}
