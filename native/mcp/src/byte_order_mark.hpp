// Domain: plugin-framework
#pragma once
#include <string_view>

namespace memoria::mcp {

//頭に付いた BOM を除いた中身。Windows の PowerShell 5.1 は、ほかのプログラムへ渡す文字の頭に付ける
[[nodiscard]] constexpr std::string_view without_byte_order_mark(std::string_view text) {
	constexpr std::string_view kMark = "\xEF\xBB\xBF";
	if (text.starts_with(kMark)) text.remove_prefix(kMark.size());
	return text;
}

}
