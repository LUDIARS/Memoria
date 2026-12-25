// Domain: daily-briefing
#include "briefing/delivery.hpp"

#include <exception>

#include "chains/side_by_side.hpp"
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

Outlets deliver(const Briefing& briefing, const Outlets& outlets, const std::string& hora_url, const DiscordOutlet& discord, chains::Step& step) {
	Outlets sent;
	const auto to_discord = [&](chains::Step& unit) {
		const std::vector<std::string> parts = discord_parts(briefing);
		if (!discord.post(parts)) throw chains::Failure("discord-unavailable", true, "Discord に投稿できませんでした", portus::UnitEffect::partial);
		unit.result(Json::object({ { "parts", parts.size() } }));
	};
	const auto to_hora = [&](chains::Step& unit) {
		if (!post_to_hora(hora_url, hora_text(briefing), unit.stop())) throw chains::Failure("hora-unavailable", true, "Hora に届きませんでした", portus::UnitEffect::unknown);
	};
	chains::side_by_side(2, 2, [&](std::size_t i) {
		if (i == 0 && outlets.discord) sent.discord = !step.attempt({ .name = "discord", .effect = portus::UnitEffect::committed }, to_discord);
		if (i == 1 && outlets.hora) sent.hora = !step.attempt({ .name = "hora", .effect = portus::UnitEffect::committed }, to_hora);
	});
	return sent;
}

Json compose_and_deliver(const Materials& materials, const Settings& settings, const DiscordOutlet& discord, chains::Step& step) {
	const chains::Part gathering{ .name = "sections" };
	const chains::Part sending{ .name = "delivery", .after = "sections", .effect = portus::UnitEffect::committed };
	step.plan(gathering);
	step.plan(sending);
	const Briefing briefing = step.run(gathering, [&](chains::Step& unit) {
		Briefing made = compose(materials, settings, unit);
		unit.result(Json::object({ { "sections", made.sections.size() } }));
		return made;
	});
	const Outlets sent = step.run(sending, [&](chains::Step& unit) { return deliver(briefing, available_outlets(settings, discord), settings.hora_url, discord, unit); });
	return Json::object({ { "sections", briefing.sections.size() }, { "discordPosted", sent.discord }, { "horaPosted", sent.hora } });
}

}
