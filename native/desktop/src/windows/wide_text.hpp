// Domain: plugin-framework
#pragma once
//UTF-8 と UTF-16 の行き来。壊れた文字は U+FFFD に置き換わる
#include <string>
#include <string_view>

namespace memoria::desktop {

[[nodiscard]] std::wstring wide(std::string_view text);
[[nodiscard]] std::string narrow(std::wstring_view text);

}
