// Domain: native-foundation
#pragma once
//正規表現の i と u の付いた比べ方 (/…/iu)

namespace memoria::server::js {

//2 つの文字の fold_case が同じなら、/iu で同じ文字とみなされる
[[nodiscard]] char32_t fold_case(char32_t code_point);

///[\p{L}\p{N}_]/iu に当たるか
[[nodiscard]] bool is_letter_or_digit(char32_t code_point);

}
