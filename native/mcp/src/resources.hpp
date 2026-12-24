// Domain: plugin-framework
#pragma once
//MCP の resource (memoria://bookmark/<番号>) と prompt (決まった頼み方)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "memoria_client.hpp"

namespace memoria::mcp {

//resources/templates/list と prompts/list の並び
[[nodiscard]] portus::Json resource_templates();
[[nodiscard]] portus::Json prompts();

//resources/read の答え。知らない場所なら nullopt、通信の失敗は std::exception
[[nodiscard]] std::optional<portus::Json> read_resource(const MemoriaClient& memoria, const std::string& address);
//prompts/get の答え。知らない名前なら nullopt
[[nodiscard]] std::optional<portus::Json> read_prompt(const std::string& name);

}
