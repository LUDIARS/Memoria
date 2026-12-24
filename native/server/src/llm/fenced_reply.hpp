// Domain: ai-hub
#pragma once
//前置きの付いた返事から、``` で囲まれた中身を取り出す。返事の全体が 1 つの囲みのものは reply_json.hpp
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::llm {

//最初の ```json … ``` の中身。囲みが無ければ全体。前後の空白は除く
[[nodiscard]] std::string_view inside_fence(std::string_view reply);

//囲みの中の、最初の [ から最後の ] まで。読めなければ空の配列
[[nodiscard]] portus::Json array_in_reply(std::string_view reply);

}
