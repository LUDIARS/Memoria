// Domain: line-integration
#include "line_relay/relay.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <utility>

#include <portus/util.hpp>

namespace memoria::server::line_relay {

using portus::Json;

namespace {

constexpr std::int64_t kMaxWaitMs = 4'000;
constexpr std::int64_t kMaxChainWaitMs = 30'000;
constexpr std::size_t kMaxUnits = 20;

//返事を集める
class Relay {
public:
	explicit Relay(const ConversationDeps& deps) : deps_(deps) {}

	//この出来事への返事を replies に足す。戻り値は、できなかったときの種類
	const char* handle(const Event& event, const Moment& at, Json& replies) {
		Answer given = answer(deps_, event, at);
		is_linked_ = is_linked_ || given.is_linked;
		is_unlinked_ = is_unlinked_ || given.is_unlinked;
		const bool has_reply = event.reply_token && !given.messages.items().empty() && used_.insert(*event.reply_token).second;
		if (has_reply) replies.push_back(Json::object({ { "replyToken", *event.reply_token }, { "messages", std::move(given.messages) } }));
		return given.failure;
	}

	[[nodiscard]] Json view(Json replies) const {
		Json out = Json::object({ { "replies", std::move(replies) } });
		if (is_linked_) out.set("linked", true);
		if (is_unlinked_) out.set("unlinked", true);
		return out;
	}

private:
	const ConversationDeps& deps_;
	std::set<std::string> used_;
	bool is_linked_ = false;
	bool is_unlinked_ = false;
};

}

Json reply_to(const ConversationDeps& deps, const std::vector<Event>& events) {
	const std::int64_t now_ms = portus::now_ms();
	Relay relay(deps);
	Json replies = Json::array();
	for (const Event& event : events) (void)relay.handle(event, { now_ms, now_ms + kMaxWaitMs }, replies);
	return relay.view(std::move(replies));
}

Json reply_to(const ConversationDeps& deps, const std::vector<Event>& events, chains::Step& step) {
	Relay relay(deps);
	Json all = Json::array();
	const std::size_t per_unit = std::max<std::size_t>((events.size() + kMaxUnits - 1) / kMaxUnits, 1);
	for (std::size_t first = 0; first < events.size(); first += per_unit) {
		const chains::Part part{ .name = "event", .key = std::to_string(first / per_unit + 1), .after = first > 0 ? "event" : "", .effect = portus::UnitEffect::committed };
		(void)step.attempt(part, [&](chains::Step& unit) {
			const std::size_t end = std::min(first + per_unit, events.size());
			Json replies = Json::array();
			const char* failure = nullptr;
			for (std::size_t i = first; i < end; ++i) {
				const std::int64_t now_ms = portus::now_ms();
				if (const char* failed = relay.handle(events[i], { now_ms, now_ms + kMaxChainWaitMs }, replies)) failure = failed;
			}
			for (const Json& reply : replies.items()) all.push_back(reply);
			unit.result(Json::object({ { "events", end - first }, { "replies", std::move(replies) } }));
			//できなかったことは、返事の文でも伝わる
			if (failure) throw chains::Failure(failure, true, "出来事に応えられませんでした", portus::UnitEffect::unknown);
		});
	}
	return relay.view(std::move(all));
}

}
