// Domain: daily-briefing
#include "briefing/routes.hpp"

#include <utility>

#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "js/date_parse.hpp"
#include "settings/store.hpp"

namespace memoria::server::briefing {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kPreviewLane = "briefing-preview";

const chains::Operation kPreview{ .number = 0x1046, .root = "briefing-preview", .timeout_ms = 35'000, .lane = kPreviewLane, .is_same_machine_only = true, .is_read_only = true };
const chains::Operation kSend{ .number = 0x1047, .root = "briefing-send", .timeout_ms = 160'000, .lane = kSendLane, .is_same_machine_only = true, .is_durable = true };

Json preview(const Materials& materials, chains::Step& step) {
	const Briefing briefing = compose(materials, briefing_settings(materials.database.with(settings::load)), step);
	Json parts = Json::array();
	for (const std::string& part : discord_parts(briefing)) parts.push_back(part);
	return Json::object({
		{ "generatedAt", js::iso_string(static_cast<double>(briefing.made_at)) }, { "blocks", to_json(briefing.sections) },
		{ "discord", std::move(parts) }, { "hora", hora_text(briefing) },
	});
}

//入り切りと時間帯に関わらず、いま送る
Json send_now(const Materials& materials, const DiscordOutlet& discord, chains::Step& step) {
	return compose_and_deliver(materials, briefing_settings(materials.database.with(settings::load)), discord, step);
}

//本文を読まずに、裏で 1 つだけ動かす
chains::Prepare only_one(chains::Ledger& ledger, chains::Ledger::Body body) {
	return [&ledger, body = std::move(body)](const RequestContext&, const Json&) {
		return chains::Order{ kOnlyTarget, [&ledger, body](const chains::WorkPtr& work) { ledger.run_in_background(work, body); } };
	};
}

}

http::Routes routes(Materials materials, DiscordOutlet discord, chains::Ledger& ledger) {
	const chains::Ledger::Body look = [materials](chains::Step& step) { return preview(materials, step); };
	const chains::Ledger::Body send = [materials, discord = std::move(discord)](chains::Step& step) { return send_now(materials, discord, step); };
	const auto look_and_wait = [&ledger, look](RequestContext&) { return http::json_reply(ledger.run_here(kPreviewLane, kOnlyTarget, look)); };
	return {
		portus::RouteDef("GET", "/api/briefing/preview", look_and_wait),
		chains::chain_only("/api/briefing/preview", kPreview, only_one(ledger, look), ledger),
		chains::with_chain({ "POST", "/api/briefing/test", [&ledger, send](RequestContext&) {
			const Json sent = ledger.run_here(kSendLane, kOnlyTarget, send);
			return http::json_reply(Json::object({ { "ok", true }, { "sections", sent.at("sections") }, { "discordPosted", sent.at("discordPosted") }, { "horaPosted", sent.at("horaPosted") } }));
		} }, kSend, only_one(ledger, send), ledger),
	};
}

}
