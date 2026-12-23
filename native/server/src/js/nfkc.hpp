#pragma once
#include <string>
#include <string_view>

namespace memoria::server::js {

//text.normalize('NFKC')。全角の英数字・半角のカナ・組文字などをそろえ、文字と濁点などを 1 文字にする。
//  1 文字に結合文字が 2 つ以上続くとき、その並びの順までは直さない
[[nodiscard]] std::string nfkc(std::string_view text);

}
