// Domain: discord-integration
#pragma once
//Gateway から届いた出来事を、届いた順に受け持ちへ渡す。待つ仕事は、別のスレッドへ回す
#include <cstdint>
#include <deque>
#include <functional>
#include <set>
#include <string>
#include <utility>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "discord/activity_capture.hpp"
#include "discord/channel_book.hpp"
#include "discord/gateway_protocol.hpp"

namespace memoria::server::discord {

struct EventHandlers {
	//全部のサーバーの中身が届いて、使えるようになった。1 度だけ呼ぶ
	std::function<void(const std::string& application_id)> on_ready;
	std::function<void(const portus::Json&)> on_message;
	std::function<void(const portus::Json&)> on_reaction;
	std::function<void(const portus::Json&)> on_interaction;
};

//どの関数も、同じ 1 つのスレッドから呼ぶ
class EventDesk {
public:
	EventDesk(ChannelBook& channels, ActivityCapture capture, EventHandlers handlers, portus::Logger log)
		: channels_(channels), capture_(std::move(capture)), handlers_(std::move(handlers)), log_(std::move(log)) {}

	void receive(GatewayEvent event, std::int64_t now_ms);
	//まだ届かないサーバーを待つのをやめる
	void stop_waiting(std::int64_t now_ms);
	[[nodiscard]] bool is_waiting_for_guilds() const { return is_logged_in_ && !is_ready_; }

private:
	void log_in(const portus::Json& data, std::int64_t now_ms);
	void become_ready(std::int64_t now_ms);
	void deliver(const GatewayEvent& event, std::int64_t now_ms);

	ChannelBook& channels_;
	ActivityCapture capture_;
	const EventHandlers handlers_;
	const portus::Logger log_;
	std::string application_id_;
	std::set<std::string> awaited_guilds_;
	std::deque<GatewayEvent> early_events_;		//使えるようになる前に届いたもの
	bool is_logged_in_ = false;
	bool is_ready_ = false;
};

}
