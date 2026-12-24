// Domain: tabula-integration
#pragma once
//拡張や保存したページから取り出した会話と Notion のページを、Tabula の文書にする (server/tabula/extraction.ts)
#include <string>

#include <portus/json.hpp>

#include "tabula/client.hpp"

namespace memoria::server::tabula {

struct ChatExtract {
	std::string source;			//"chatgpt"・"claude"・"gemini"
	portus::Json url;
	std::string title;
	portus::Json conversation_id;
	portus::Json memo;
	portus::Json messages;		//[{ role, text }]。空の発言は飛ばす
};
[[nodiscard]] Document chat_document(const ChatExtract& chat);
//空でない発言か
[[nodiscard]] bool has_text(const portus::Json& message);

struct NotionExtract {
	std::string url;
	std::string title;
	portus::Json page_id;
	portus::Json memo;
	portus::Json blocks;		//[{ kind, text, … }]
};
[[nodiscard]] Document notion_document(const NotionExtract& page);

}
