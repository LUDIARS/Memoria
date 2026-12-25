// Domain: line-integration
#pragma once
//LINE の 1 つの出来事への返事 (server/line-relay/conversation.ts)。本文と返事の鍵 (replyToken) は記録に出さない
#include <portus/json.hpp>
#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "line_relay/actions.hpp"
#include "line_relay/events.hpp"

namespace memoria::server::line_relay {

struct ConversationDeps {
	db::SharedDatabase& database;
	Actions actions;
	portus::Logger log;
};

struct Answer {
	portus::Json messages = portus::Json::array();
	bool is_linked = false;			//この出来事でつながった
	bool is_unlinked = false;		//この出来事でつながりが消えた
	//できなかったときの種類。actio-unavailable・storage-failed。messages は、そのことを伝える文になる
	const char* failure = nullptr;
};

//失敗しても例外にせず、その出来事への返事にする (同じ要求の、ほかの出来事への返事を失わないため)
[[nodiscard]] Answer answer(const ConversationDeps& deps, const Event& event, const Moment& at);

}
