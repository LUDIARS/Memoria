// Domain: daily-briefing
#include "briefing/routes.hpp"

#include <utility>

#include "http/reply.hpp"
#include "js/date_parse.hpp"
#include "settings/store.hpp"

namespace memoria::server::briefing {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

Reply preview(const Materials& materials) {
	const Briefing briefing = compose(materials, briefing_settings(materials.database.with(settings::load)));
	Json parts = Json::array();
	for (const std::string& part : discord_parts(briefing)) parts.push_back(part);
	return http::json_reply(Json::object({
		{ "generatedAt", js::iso_string(static_cast<double>(briefing.made_at)) }, { "blocks", to_json(briefing.sections) },
		{ "discord", std::move(parts) }, { "hora", hora_text(briefing) },
	}));
}

//入り切りと時間帯に関わらず、いま送る
Reply send_now(const Materials& materials, const DiscordOutlet& discord) {
	const Settings settings = briefing_settings(materials.database.with(settings::load));
	const Briefing briefing = compose(materials, settings);
	const Outlets sent = deliver(briefing, available_outlets(settings, discord), settings.hora_url, discord, materials.outside.stop);
	return http::json_reply(Json::object({ { "ok", true }, { "sections", briefing.sections.size() }, { "discordPosted", sent.discord }, { "horaPosted", sent.hora } }));
}

}

http::Routes routes(Materials materials, DiscordOutlet discord) {
	return {
		portus::RouteDef("GET", "/api/briefing/preview", [materials](RequestContext&) { return preview(materials); }),
		portus::RouteDef("POST", "/api/briefing/test", [materials, discord = std::move(discord)](RequestContext&) { return send_now(materials, discord); }),
	};
}

}
