// Domain: native-foundation
#pragma once
//日本語の混ざる名前を並べるための鍵 (localeCompare の代わり)
#include <string>
#include <string_view>

namespace memoria::server::js {

//大文字と小文字、ひらがなとカタカナ、全角と半角を同じ字とみなした文字列。文字コードの順に比べる。
//  ICU の並びとは、漢字どうしや、濁点・小さい字のあるカナで違うことがある。同じ鍵になる名前は、呼ぶ側が元の文字列で順を決める
[[nodiscard]] std::string sort_key(std::string_view name);

//sort_key の順。同じなら元の文字列の順
[[nodiscard]] bool sorts_before(std::string_view left, std::string_view right);

}
