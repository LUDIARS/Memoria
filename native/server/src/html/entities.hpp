// Domain: native-foundation
#pragma once
//実体参照を文字へ戻す
#include <string>
#include <string_view>

namespace memoria::server::html {

//he.decode と同じ (名前つき 2125 個・";" の無い昔の書き方・数値)
[[nodiscard]] std::string decode_entities(std::string_view text);

}
