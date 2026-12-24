// Domain: daily-briefing
#include "briefing/delivery.hpp"

#include <exception>

#include "net/known_service.hpp"

namespace memoria::server::briefing {

using portus::Json;

namespace {

constexpr int kHoraTimeoutMs = 8'000;

bool post_to_hora(const std::string& url, const std::string& text, const runtime::StopFlag& stop) {
	try {
		return net::call_service({
			.url = url, .headers = {},
			.body = Json::object({ { "source", "memoria-briefing" }, { "kind", "briefing" }, { "text", text } }),
			.timeout_ms = kHoraTimeoutMs,
		}, stop).ok();
	} catch (const std::exception&) {
		return false;
	}
}

}

Outlets available_outlets(const Settings& settings, const DiscordOutlet& discord) {
	return {
		.discord = settings.sends_to_discord && discord.is_ready && discord.is_ready(),
		.hora = settings.sends_to_hora && !settings.hora_url.empty(),
	};
}

Outlets deliver(const Briefing& briefing, const Outlets& outlets, const std::string& hora_url, const DiscordOutlet& discord, const runtime::StopFlag& stop) {
	return {
		.discord = outlets.discord && discord.post(discord_parts(briefing)),
		.hora = outlets.hora && post_to_hora(hora_url, hora_text(briefing), stop),
	};
}

}
