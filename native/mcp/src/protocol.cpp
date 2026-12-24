// Domain: plugin-framework
#include "protocol.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include "js/pretty_json.hpp"
#include "resources.hpp"
#include "tools.hpp"

namespace memoria::mcp {

using portus::Json;

namespace {

//新しい順。相手が知らない版を言ってきたら、いちばん新しいものを返す
constexpr std::array<std::string_view, 5> kProtocolVersions = { "2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05", "2024-10-07" };
constexpr int kMethodNotFound = -32601;
constexpr int kInvalidParams = -32602;
constexpr int kInternalError = -32603;

class RpcError : public std::runtime_error {
public:
	RpcError(int error_code, const std::string& message) : std::runtime_error(message), code(error_code) {}
	int code;
};

//Node 版の部品が付ける形
std::string invalid_params(const std::string& reason) {
	return "MCP error " + std::to_string(kInvalidParams) + ": " + reason;
}

Json text_result(const std::string& text) {
	return Json::object({ { "content", Json::array({ Json::object({ { "type", "text" }, { "text", text } }) }) } });
}

Json failed_result(const std::string& reason) {
	Json out = text_result(reason);
	out.set("isError", true);
	return out;
}

Json initialize(const Json& params) {
	const Json& asked = params.at("protocolVersion");
	if (!asked.is_string()) throw RpcError(kInvalidParams, invalid_params("protocolVersion is required"));
	const bool is_known = std::ranges::find(kProtocolVersions, asked.as_string()) != kProtocolVersions.end();
	const Json can_change = Json::object({ { "listChanged", true } });
	return Json::object({
		{ "protocolVersion", is_known ? asked : Json(kProtocolVersions.front()) },
		{ "capabilities", Json::object({ { "tools", can_change }, { "resources", can_change }, { "prompts", can_change } }) },
		{ "serverInfo", Json::object({ { "name", "memoria" }, { "version", "0.1.0" } }) },
	});
}

Json list_tools() {
	Json tools = Json::array();
	for (const Tool& tool : all_tools()) {
		tools.push_back(Json::object({
			{ "name", tool.name }, { "title", tool.title }, { "description", tool.description }, { "inputSchema", schema_of(tool.arguments) }, { "execution", Json::object({ { "taskSupport", "forbidden" } }) },
		}));
	}
	return Json::object({ { "tools", std::move(tools) } });
}

const std::string& required_text(const Json& params, const char* key) {
	const Json& value = params.at(key);
	if (!value.is_string()) throw RpcError(kInvalidParams, invalid_params(std::string(key) + " is required"));
	return value.as_string();
}

//道具の失敗は、JSON-RPC の失敗ではなく、相手 (LLM) が読む答えとして返す
Json call_tool(const MemoriaClient& memoria, const Json& params) {
	const std::string& name = required_text(params, "name");
	const Json* const given = params.find("arguments");
	if (given && !given->is_object()) throw RpcError(kInvalidParams, invalid_params("arguments must be an object"));
	const auto tool = std::ranges::find(all_tools(), name, &Tool::name);
	if (tool == all_tools().end()) return failed_result(invalid_params("Tool " + name + " not found"));
	if (const std::string problems = find_problems(tool->arguments, given); !problems.empty()) {
		return failed_result(invalid_params("Input validation error: Invalid arguments for tool " + name + ": " + problems));
	}
	try {
		return text_result(server::js::pretty_json(tool->run(memoria, *given)));
	} catch (const std::exception& error) {
		return failed_result(error.what());
	}
}

Json dispatch(const MemoriaClient& memoria, const Call& call) {
	if (call.method == "ping") return Json::object();
	if (call.method == "initialize") return initialize(call.params);
	if (call.method == "tools/list") return list_tools();
	if (call.method == "tools/call") return call_tool(memoria, call.params);
	if (call.method == "resources/list") return Json::object({ { "resources", Json::array() } });
	if (call.method == "resources/templates/list") return Json::object({ { "resourceTemplates", resource_templates() } });
	if (call.method == "prompts/list") return Json::object({ { "prompts", prompts() } });
	if (call.method == "resources/read") {
		const std::string& address = required_text(call.params, "uri");
		std::optional<Json> found = read_resource(memoria, address);
		if (!found) throw RpcError(kInvalidParams, invalid_params("Resource " + address + " not found"));
		return std::move(*found);
	}
	if (call.method == "prompts/get") {
		const std::string& name = required_text(call.params, "name");
		std::optional<Json> found = read_prompt(name);
		if (!found) throw RpcError(kInvalidParams, invalid_params("Prompt " + name + " not found"));
		return std::move(*found);
	}
	throw RpcError(kMethodNotFound, "Method not found");
}

std::string failure(const Call& call, int code, const char* message) {
	return Json::object({ { "jsonrpc", "2.0" }, { "id", call.id }, { "error", Json::object({ { "code", code }, { "message", message } }) } }).dump();
}

bool is_call_id(const Json& id) {
	return id.is_string() || (id.is_number() && std::trunc(id.as_number()) == id.as_number());
}

}

std::optional<Call> read_call(std::string_view line) {
	Json message;
	try {
		message = Json::parse(line);
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
	const Json* const params = message.find("params");
	if (message.at("jsonrpc") != Json("2.0") || !message.at("method").is_string() || !is_call_id(message.at("id")) || (params && !params->is_object())) return std::nullopt;
	return Call{ message.at("id"), message.at("method").as_string(), params ? *params : Json() };
}

bool needs_memoria(const Call& call) {
	return call.method == "tools/call" || call.method == "resources/read";
}

std::string answer(const MemoriaClient& memoria, const Call& call) {
	try {
		return Json::object({ { "result", dispatch(memoria, call) }, { "jsonrpc", "2.0" }, { "id", call.id } }).dump();
	} catch (const RpcError& error) {
		return failure(call, error.code, error.what());
	} catch (const std::exception& error) {
		return failure(call, kInternalError, error.what());
	}
}

}
