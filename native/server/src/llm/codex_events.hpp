// Domain: ai-hub
#pragma once
#include <string>
#include <string_view>

namespace memoria::server::llm {

//`codex exec --json` の出力 (1 行 1 出来事) から、最後の返事の文を取り出す。1 つも見つからなければ出力をそのまま返す
[[nodiscard]] std::string last_codex_message(std::string_view output);

}
