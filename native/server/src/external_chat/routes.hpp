// Domain: memo-and-diary
#pragma once
//Web 版の Claude・Gemini などとの会話の控え (external_chat_messages)。拡張と MCP が送り、画面が読む
#include <cstdint>
#include <string>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::external_chat {

struct Message {
	std::string source;
	portus::Json conversation_id;		//無ければ null
	portus::Json role;
	std::string text;
	portus::Json metadata;				//無ければ null
};
//控えに 1 件足し、その番号を返す
std::int64_t keep_message(db::Database& db, const Message& message);

//POST・GET /api/external-chat/messages
[[nodiscard]] http::Routes routes(db::SharedDatabase& database);

}
