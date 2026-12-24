// Domain: feed-ingestion
#pragma once
//ディグ (深く調べる) の、LLM への依頼文
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::dig {

//画面で選べる検索エンジンの一覧 [{ key, name, label }]
[[nodiscard]] portus::Json search_engines();

//同じテーマで前に調べたこと
struct ThemeContext {
	std::vector<std::string> queries;
	std::vector<std::string> topics;
	std::vector<std::string> source_urls;
};

struct Theme {
	std::string name;
	ThemeContext context;
};

//検索結果の一覧だけを、急いで返させる
[[nodiscard]] std::string preview_prompt(const std::string& query, std::string_view engine);
//ページを読んで、要約と出典を返させる
[[nodiscard]] std::string research_prompt(const std::string& query, std::string_view engine, const std::optional<Theme>& theme);

}
