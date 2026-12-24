// Domain: ai-hub
#pragma once
//記事を 1 つの Markdown のファイルにする (server/ai-hub/markdown.ts)
#include <string>

#include <portus/json.hpp>

namespace memoria::server::ai_hub {

struct MarkdownFile {
	std::string name;		//"2026-06-27-記事の題名.md"
	std::string text;		//題名や日付の見出し (YAML)・本文・出所
};
[[nodiscard]] MarkdownFile markdown_file(const portus::Json& article);

}
