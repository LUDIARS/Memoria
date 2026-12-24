// Domain: usage-trends
#pragma once
//よく出てくる言葉: 見たページとブックマークの題名、ディグの問い、辞書の言葉から数える
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::trends {

[[nodiscard]] std::vector<std::string> recent_titles(db::Database& db, double days);

//英数字の 3 文字以上と、かな・漢字の 2 文字以上の並び。小文字にし、ありふれた言葉は除く
[[nodiscard]] std::vector<std::string> words_in(std::string_view text);

//{ word, count } の上位 30。同じ題名の中の繰り返しは 1 回と数える
[[nodiscard]] portus::Json keywords(const std::vector<std::string>& texts);

}
