// Domain: spending-log
#pragma once
//助言の依頼文 (server/spending-log/advice-prompt.ts)。載せるのは集計だけで、品名・座標・1 件ごとの記録は載せない
#include <string>

#include <portus/json.hpp>

namespace memoria::server::spending_log {

[[nodiscard]] const std::string& advice_system_prompt();
//analytics は analyze() の結果
[[nodiscard]] std::string advice_prompt(const portus::Json& analytics);

}
