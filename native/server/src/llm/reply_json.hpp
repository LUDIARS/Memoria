#pragma once
//「JSON だけを返して」と頼んだ返事を読む。前置きやコードフェンスが付くことがあるので、最初の { から最後の } までを取り出す
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::llm {

//波括弧が無ければ、前後の空白を除いた全体
[[nodiscard]] std::string_view json_part(std::string_view reply);

//読めないか null なら、理由だけを書いた std::runtime_error。それ以外は何の値でもあり得る
[[nodiscard]] portus::Json parse_json(std::string_view text);

//返事の全体を囲む ``` を外してから、json_part を読む。null は失敗にせず、そのまま返す
[[nodiscard]] portus::Json parse_fenced(std::string_view reply);

//「配列だけを返して」と頼んだ返事。最初の囲み (```) の中か全体の、最初の [ から最後の ] まで。読めなければ空の配列
[[nodiscard]] portus::Json find_json_array(std::string_view reply);

}
