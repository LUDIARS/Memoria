// Domain: web-frontend
#pragma once
//おすすめの一覧と、「参考にならない」と決めたもの
#include <set>
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::ai_screen {

inline constexpr const char* kRecommendPath = "/ui/ai/recommend";

//state は /api/recommendations の応答。saved は、もうブックマークにある URL
[[nodiscard]] Html recommend_view(const portus::Json& state, const std::set<std::string>& saved);

//まだ「参考にならない」と決めていないもの
[[nodiscard]] portus::Json open_items(const portus::Json& state);

//断るわけを書くフォーム
[[nodiscard]] Html not_useful_form(const std::string& title, const std::string& url);

[[nodiscard]] Html recommend_help();

}
