// Domain: discord-integration
#include "discord/event_desk.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr std::size_t kMaxEarlyEvents = 1000;

}

void EventDesk::receive(GatewayEvent event, std::int64_t now_ms) {
	channels_.apply(event.type, event.data);
	if (event.type == "READY") return log_in(event.data, now_ms);
	if (event.type == "RESUMED") return;
	if (event.type == "GUILD_CREATE" || event.type == "GUILD_DELETE") {
		capture_.apply(event.type, event.data, now_ms);
		awaited_guilds_.erase(event.data.at("id").as_string());
		if (is_waiting_for_guilds() && awaited_guilds_.empty()) become_ready(now_ms);
		return;
	}
	if (is_ready_) deliver(event, now_ms);
	else if (early_events_.size() < kMaxEarlyEvents) early_events_.push_back(std::move(event));
}

void EventDesk::log_in(const Json& data, std::int64_t now_ms) {
	//つなぎ直したときは、もう使えるようになっている
	if (is_ready_) return;
	is_logged_in_ = true;
	application_id_ = data.at("application").at("id").as_string();
	log_.info("[discord] logged in as " + data.at("user").at("username").as_string());
	awaited_guilds_.clear();
	for (const Json& guild : data.at("guilds").items()) awaited_guilds_.insert(guild.at("id").as_string());
	if (awaited_guilds_.empty()) become_ready(now_ms);
}

void EventDesk::stop_waiting(std::int64_t now_ms) {
	if (is_waiting_for_guilds()) become_ready(now_ms);
}

void EventDesk::become_ready(std::int64_t now_ms) {
	is_ready_ = true;
	handlers_.on_ready(application_id_);
	for (const GatewayEvent& event : early_events_) deliver(event, now_ms);
	early_events_.clear();
}

void EventDesk::deliver(const GatewayEvent& event, std::int64_t now_ms) {
	capture_.apply(event.type, event.data, now_ms);
	if (event.type == "MESSAGE_CREATE") handlers_.on_message(event.data);
	else if (event.type == "MESSAGE_REACTION_ADD") handlers_.on_reaction(event.data);
	else if (event.type == "INTERACTION_CREATE") handlers_.on_interaction(event.data);
}

}
