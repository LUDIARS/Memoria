#pragma once
//Web 版の Claude・Gemini などとの会話の控え (external_chat_messages)。拡張と MCP が送り、画面が読む
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::external_chat {

//POST・GET /api/external-chat/messages
[[nodiscard]] http::Routes routes(db::SharedDatabase& database);

}
