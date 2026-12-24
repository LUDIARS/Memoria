// Domain: native-foundation
#pragma once
//パスと UTF-8 の文字列の行き来。C++20 から u8string が char8_t になり、u8path は非推奨になった
//  Windows の std::string は既定では ANSI のコードページとして読まれるので、必ずここを通す
#include <filesystem>
#include <string>
#include <string_view>

namespace memoria::shared {

[[nodiscard]] std::filesystem::path path_from_utf8(std::string_view text);
[[nodiscard]] std::string utf8_from_path(const std::filesystem::path& path);

}
