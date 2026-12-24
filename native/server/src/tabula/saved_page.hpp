// Domain: tabula-integration
#pragma once
//保存したページの HTML から、LLM との会話と Notion の本文を読む (server/parsers/)
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::tabula {

//URL のホストから分かる会話のサービス ("chatgpt"・"claude"・"gemini")。違えば nullopt
[[nodiscard]] std::optional<std::string> chat_source_of(std::string_view url);
[[nodiscard]] bool is_notion_url(std::string_view url);
//URL の中のページの番号 (32 桁の 16 進数)。無ければ nullopt
[[nodiscard]] std::optional<std::string> notion_page_id(std::string_view url);

struct SavedPage {
	std::string title;
	portus::Json parts = portus::Json::array();		//発言 [{ role, text }] か、Notion のブロック [{ kind, … }]
};
//知らない source なら、発言は空
[[nodiscard]] SavedPage read_chat_page(std::string_view html, std::string_view source);
[[nodiscard]] SavedPage read_notion_page(std::string_view html);

}
