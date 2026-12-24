// Domain: native-foundation
#pragma once
//parseFloat(text): 先頭の数だけを読み、後ろの文字は無視する
#include <optional>
#include <string_view>

namespace memoria::server::js {

//先頭に数が無ければ nullopt (JS の NaN)。"Infinity" も読む
[[nodiscard]] std::optional<double> parse_float(std::string_view text);

}
