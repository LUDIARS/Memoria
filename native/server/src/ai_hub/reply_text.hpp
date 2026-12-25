// Domain: ai-hub
#pragma once
//LLM の返事から、記事の本文と JSON の配列を取り出す
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::ai_hub {

//囲み (```) の中か全体を読み、読めなければ最初の [ から最後の ] までを読む。配列が無ければ nullopt
[[nodiscard]] std::optional<portus::Json> find_json_array(std::string_view reply);
//配列が無ければ空
[[nodiscard]] portus::Json first_json_array(std::string_view reply);

struct ArticleText {
	std::string title;
	std::string body;
};
//Markdown の返事を、頭の見出し (# 題名) と本文に分ける。見出しが無ければ fallback_title
[[nodiscard]] ArticleText split_article(std::string_view markdown, const std::string& fallback_title);

//昔の版が、返事の JSON をそのまま本文に入れてしまった記事を直す。JSON でなければ nullopt
[[nodiscard]] std::optional<ArticleText> repair_article(const std::string& stored_body, const std::string& fallback_title);

}
