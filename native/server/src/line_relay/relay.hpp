// Domain: line-integration
#pragma once
//Concordia から届いた出来事をまとめて処理する (server/line-relay/relay.ts)。LINE へ返すのは Concordia
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "line_relay/conversation.hpp"

namespace memoria::server::line_relay {

//{ replies: [{ replyToken, messages }], linked?, unlinked? }。1 つの replyToken は 1 度だけ使う。
//LINE へ返事をする時間のうちに終わる (相手を待つのは全部で 4 秒まで。Concordia は 5 秒で諦める)
[[nodiscard]] portus::Json reply_to(const ConversationDeps& deps, const std::vector<Event>& events);

//同じことを、step の下の単位に分けて順に進める。返事は、終わった単位の結果から先に届く。相手を待つのは、出来事ごとに 30 秒まで
[[nodiscard]] portus::Json reply_to(const ConversationDeps& deps, const std::vector<Event>& events, chains::Step& step);

}
