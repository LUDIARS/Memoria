// Domain: discord-integration
#include "discord/channel_book.hpp"

#include <utility>

namespace memoria::server::discord {

using portus::Json;

namespace {

int type_from(const Json& written) {
	constexpr double kLargest = 1000;
	const double type = written.as_number(-1);
	return type >= 0 && type < kLargest ? static_cast<int>(type) : -1;
}

}

Channel channel_from(const Json& written, const std::string& guild_id) {
	return {
		.id = written.at("id").as_string(), .guild_id = guild_id.empty() ? written.at("guild_id").as_string() : guild_id,
		.parent_id = written.at("parent_id").as_string(), .name = written.at("name").as_string(), .type = type_from(written.at("type")),
	};
}

void ChannelBook::apply(const std::string& event, const Json& data) {
	const std::lock_guard lock(mutex_);
	if (event == "GUILD_CREATE") replace_guild(data);
	else if (event == "GUILD_DELETE") {
		//unavailable は、Discord の側の一時的な不調
		if (data.at("unavailable").as_bool()) return;
		const std::string& id = data.at("id").as_string();
		guilds_.erase(id);
		std::erase_if(channels_, [&](const auto& entry) { return entry.second.guild_id == id; });
	} else if (event == "CHANNEL_CREATE" || event == "CHANNEL_UPDATE" || event == "THREAD_CREATE" || event == "THREAD_UPDATE") {
		Channel channel = channel_from(data, "");
		channels_[channel.id] = std::move(channel);
	} else if (event == "CHANNEL_DELETE" || event == "THREAD_DELETE") channels_.erase(data.at("id").as_string());
}

void ChannelBook::replace_guild(const Json& guild) {
	const std::string& id = guild.at("id").as_string();
	guilds_.insert(id);
	std::erase_if(channels_, [&](const auto& entry) { return entry.second.guild_id == id; });
	for (const char* list : { "channels", "threads" }) {
		for (const Json& written : guild.at(list).items()) {
			Channel channel = channel_from(written, id);
			channels_[channel.id] = std::move(channel);
		}
	}
}

void ChannelBook::add(Channel channel) {
	const std::lock_guard lock(mutex_);
	channels_[channel.id] = std::move(channel);
}

bool ChannelBook::knows_guild(const std::string& guild_id) const {
	const std::lock_guard lock(mutex_);
	return guilds_.contains(guild_id);
}

std::optional<Channel> ChannelBook::find(const std::string& id) const {
	const std::lock_guard lock(mutex_);
	const auto found = channels_.find(id);
	return found == channels_.end() ? std::nullopt : std::optional(found->second);
}

std::optional<Channel> ChannelBook::find_named(const std::string& guild_id, int type, const std::string& name, const std::optional<std::string>& parent_id) const {
	const std::lock_guard lock(mutex_);
	for (const auto& [id, channel] : channels_) {
		if (channel.guild_id == guild_id && channel.type == type && channel.name == name && (!parent_id || channel.parent_id == *parent_id)) return channel;
	}
	return std::nullopt;
}

}
