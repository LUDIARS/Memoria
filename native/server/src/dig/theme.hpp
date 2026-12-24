// Domain: feed-ingestion
#pragma once
//調べたいことの文から、続きものをまとめるための短いテーマを取り出す
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::dig {

//最初の一文から URL と「〜について調べて」などの頼み言葉を除いたもの (30 文字まで)。何も残らなければ nullopt
[[nodiscard]] std::optional<std::string> derive_theme(std::string_view query);

}
