// Domain: line-integration
#include "line_relay/relay.hpp"

#include <cstdint>
#include <set>
#include <string>
#include <utility>

#include <portus/util.hpp>

namespace memoria::server::line_relay {

using portus::Json;

Json reply_to(const ConversationDeps& deps, const std::vector<Event>& events) {
	Json replies = Json::array();
	Json out = Json::object({ { "replies", Json() } });
	std::set<std::string> used;
	const std::int64_t now_ms = portus::now_ms();
	for (const Event& event : events) {
		Answer given = answer(deps, event, now_ms);
		if (given.is_linked) out.set("linked", true);
		if (given.is_unlinked) out.set("unlinked", true);
		if (!event.reply_token || given.messages.items().empty() || !used.insert(*event.reply_token).second) continue;
		replies.push_back(Json::object({ { "replyToken", *event.reply_token }, { "messages", std::move(given.messages) } }));
	}
	out.set("replies", std::move(replies));
	return out;
}

}
