// Domain: line-integration
#pragma once
//Concordia から届いた出来事をまとめて処理する (server/line-relay/relay.ts)。LINE へ返すのは Concordia
#include <vector>

#include <portus/json.hpp>

#include "line_relay/conversation.hpp"

namespace memoria::server::line_relay {

//{ replies: [{ replyToken, messages }], linked?, unlinked? }。1 つの replyToken は 1 度だけ使う
[[nodiscard]] portus::Json reply_to(const ConversationDeps& deps, const std::vector<Event>& events);

}
