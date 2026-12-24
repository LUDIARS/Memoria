// Domain: shopping-search
#pragma once
//品の説明の文から、値段・送料・値引きの言葉を読む
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "shopping/source.hpp"

namespace memoria::server::shopping {

//最初に出てくる「¥1,234」か「1,234 円」があるか
[[nodiscard]] bool has_price(std::string_view text);

//数だけの文字列か、その中の値段。空の文字列は 0 円
[[nodiscard]] std::optional<double> yen_in(std::string_view text);
//数か文字列でなければ nullopt
[[nodiscard]] std::optional<double> yen_of(const portus::Json& value);

//"30% OFF"・"セール" など、最初に出てくるもの
[[nodiscard]] std::optional<std::string> find_sale_label(std::string_view text);

//「送料無料」「送料 500 円」。書かれていなければ、店の設定から決める
[[nodiscard]] Shipping shipping_in_text(std::string_view text, const Source& source);
[[nodiscard]] Shipping shipping_of_source(const Source& source);

}
