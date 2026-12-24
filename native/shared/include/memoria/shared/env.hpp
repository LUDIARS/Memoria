// Domain: native-foundation
#pragma once
//環境変数を読む。無いことと空文字列を区別する (Node の process.env と同じ)
#include <optional>
#include <string>

namespace memoria::shared {

[[nodiscard]] std::optional<std::string> read_env(const char* name);

}
