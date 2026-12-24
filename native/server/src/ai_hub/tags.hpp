// Domain: ai-hub
#pragma once
//記事のタグの並び [{ category, value }]
#include <string>

#include <portus/json.hpp>

namespace memoria::server::ai_hub {

//リポジトリの名前から付けるタグの分類。残りの分類は LLM が付ける
inline constexpr const char* kProjectCategory = "プロジェクト";

[[nodiscard]] portus::Json make_tag(std::string category, std::string value);
//同じタグとみなす比べ方
[[nodiscard]] std::string tag_key(const portus::Json& tag);

//DB の列や返事の配列から、分類と値のそろったものだけを読む
[[nodiscard]] portus::Json stored_tags(const portus::Json& written);
//LLM の返事の配列を読む。知らない分類は「その他」にし、同じものは 1 つにする
[[nodiscard]] portus::Json suggested_tags(const portus::Json& written);
//first の後ろに second を足す。同じものは 1 つにする
[[nodiscard]] portus::Json merged_tags(const portus::Json& first, const portus::Json& second);

}
