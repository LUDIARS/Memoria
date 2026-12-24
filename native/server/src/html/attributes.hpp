// Domain: native-foundation
#pragma once
//タグの中の属性の並びを読む
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::html {

//attributes の中の lower_name の値 (実体参照は戻さない)。無ければ nullopt、値が無ければ空文字列
//  node-html-parser の rawAttributes と同じ: 同じ綴りが重なれば空でない最初のもの、大文字小文字だけ違うものは後のもの
[[nodiscard]] std::optional<std::string_view> raw_attribute(std::string_view attributes, std::string_view lower_name);

}
