// Domain: service-runtime
#pragma once
//チェーンの封筒には小数を入れられないので、小数になりうる項目を文字列にする
#include <initializer_list>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::chains {

//value の中の、どの深さでも、名前が keys に入る項目の数を文字列にした写し (4.5 → "4.5"、4 → "4")
[[nodiscard]] portus::Json numbers_as_text(const portus::Json& value, std::initializer_list<std::string_view> keys);

}
