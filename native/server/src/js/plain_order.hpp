// Domain: native-foundation
#pragma once
#include <string_view>

namespace memoria::server::js {

//a.localeCompare(b) と同じ向きの数。日付・時刻・通貨の記号に出てくる ASCII の文字だけを、JS と同じ順に並べる
[[nodiscard]] int compare_plain_text(std::string_view a, std::string_view b);

}
