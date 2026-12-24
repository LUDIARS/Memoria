// Domain: home-presence-notice
#include "home_presence/destinations.hpp"

#include <algorithm>
#include <exception>
#include <utility>

namespace memoria::server::home_presence {

using portus::Json;

std::vector<Destination> destinations_from(const Json& value) {
	std::vector<Destination> out;
	for (const Json& given : value.items()) {
		const std::string& kind = given.at("kind").as_string();
		if (kind != "line" && kind != "discord") continue;
		Destination destination{ .is_line = kind == "line", .channel = {} };
		if (!destination.is_line) {
			const std::string& channel = given.at("channel").as_string();
			destination.channel = std::ranges::find(kDiscordChannels, channel) == kDiscordChannels.end() ? kDiscordChannels.front() : channel;
		}
		if (std::ranges::find(out, destination) == out.end()) out.push_back(std::move(destination));
	}
	return out;
}

Json to_json(const std::vector<Destination>& destinations) {
	Json out = Json::array();
	for (const Destination& destination : destinations) {
		Json view = Json::object({ { "kind", destination.kind() } });
		if (!destination.is_line) view.set("channel", destination.channel);
		out.push_back(std::move(view));
	}
	return out;
}

namespace {

bool can_send(const Senders& senders, const Destination& destination) {
	if (destination.is_line) return static_cast<bool>(senders.line);
	return senders.discord && (!senders.is_discord_ready || senders.is_discord_ready());
}

}

std::vector<SendResult> send_to(const std::vector<Destination>& destinations, const std::string& text, const Senders& senders) {
	std::vector<SendResult> results;
	for (const Destination& destination : destinations) {
		SendResult result{ .kind = destination.kind(), .is_ok = false, .reason = {} };
		if (!can_send(senders, destination)) {
			result.reason = std::string(result.kind) + " は未起動";
		} else {
			try {
				result.is_ok = destination.is_line ? senders.line(text) : senders.discord(destination.channel, text);
				if (!result.is_ok) result.reason = std::string(result.kind) + " へ送れませんでした";
			} catch (const std::exception& error) {
				result.reason = error.what();
			}
		}
		results.push_back(std::move(result));
	}
	return results;
}

}
