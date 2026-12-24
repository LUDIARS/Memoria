// Domain: plugin-framework
#pragma once
//Claude Code と Codex の UserPromptSubmit のフックから、活動の記録を作る
#include <cstdint>
#include <optional>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::mcp::hooks {

enum class PromptSource { claude_code, codex };

//payload は標準入力に届いた JSON。読めなければ nullopt。依頼の文は、頭の 240 文字だけを残す
[[nodiscard]] std::optional<portus::Json> prompt_event(PromptSource source, std::string_view payload, std::int64_t now_ms);

}
