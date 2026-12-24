// Domain: line-integration
#pragma once
//LINE の発言と返事の文を、文字 (Unicode の番号) で数えて扱う
#include <cstddef>
#include <string>
#include <string_view>

namespace memoria::server::line_relay {

//[...text].length
[[nodiscard]] std::size_t count_characters(std::string_view text);
//[...text].slice(0, count).join('')
[[nodiscard]] std::string first_characters(std::string_view text, std::size_t count);

//改行や制御文字を空白に直し、続いた空白を 1 つにして、前後を落とす
[[nodiscard]] std::string one_line(std::string_view text);
//先頭の空白を落とす
[[nodiscard]] std::string_view without_leading_space(std::string_view text);

}
