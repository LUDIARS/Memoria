// Domain: word-clouds
#pragma once
//済んだクラウドを何枚か 1 枚にまとめる (LLM は使わない)
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::word_clouds {

//{ summary, words, merged_from, base_summary }。何枚にも出てくる語ほど重くなる。clouds は store の find の形
[[nodiscard]] portus::Json merged_result(const std::vector<portus::Json>& clouds);

}
