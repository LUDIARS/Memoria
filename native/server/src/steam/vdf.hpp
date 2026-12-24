// Domain: activity-tracking
#pragma once
//Steam の設定ファイル (VDF) を読む: "鍵" "値" と "鍵" { … } の並び
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::steam {

//値は文字列かオブジェクト。壊れた所は飛ばして、読めた所までを返す。入れ子が深すぎれば std::runtime_error
[[nodiscard]] portus::Json parse_vdf(std::string_view text);

//大文字と小文字を区別しないで引く (Steam の版や OS で揺れる)。無ければ null
[[nodiscard]] const portus::Json& at_any_case(const portus::Json& object, std::string_view key);

}
