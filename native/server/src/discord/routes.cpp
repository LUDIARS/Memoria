// Domain: discord-integration
#include "discord/routes.hpp"

#include <string>
#include <utility>

#include <portus/text.hpp>

#include "discord/settings.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::discord {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

using Names = std::pair<const char*, const char*>;		//画面の項目と、設定の名前

constexpr Names kSwitches[] = {
	{ "enabled", "features.discord.enabled" },
	{ "captureMessage", "features.discord.capture.message" },
	{ "capturePresence", "features.discord.capture.presence" },
	{ "captureVoice", "features.discord.capture.voice" },
	{ "captureReaction", "features.discord.capture.reaction" },
	{ "aiProcess", "features.discord.ai_process" },
	{ "mentionNotify", "features.discord.mention_notify" },
	{ "announce", "features.discord.announce" },
	{ "autoTask", "features.discord.autoproc.task" },
	{ "autoMemo", "features.discord.autoproc.memo" },
	{ "autoBookmark", "features.discord.autoproc.bookmark" },
	{ "autoMeal", "features.discord.autoproc.meal" },
	{ "autoRecommend", "features.discord.autoproc.recommend" },
};
constexpr Names kTexts[] = {
	{ "selfUserId", "features.discord.self_user_id" },
	{ "guildId", "features.discord.guild_id" },
	{ "newsTime", "features.discord.news_time" },
	{ "recommendTime", "features.discord.recommend_time" },
};

Json shown(const settings::Values& values) {
	return to_json(settings_from(values));
}

Reply show_config(db::SharedDatabase& database, const EnvLookup& env) {
	const settings::Values values = database.with(settings::load);
	const std::string missing = missing_setting(values, env);
	return http::json_reply(Json::object({ { "config", shown(values) }, { "token_set", !token_from(values, env).empty() }, { "ready", missing.empty() }, { "reason", missing } }));
}

Reply change_config(db::SharedDatabase& database, const EnvLookup& env, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	settings::Patch patch;
	for (const auto& [field, key] : kSwitches) {
		if (const Json* const value = body.find(field)) patch[key] = js::truthy(*value) ? "1" : "0";
	}
	for (const auto& [field, key] : kTexts) {
		if (body.at(field).is_string()) patch[key] = std::string(portus::ecma_trim(body.at(field).as_string()));
	}
	//空なら、今の token のまま
	if (const std::string_view token = portus::ecma_trim(body.at("botToken").as_string()); !token.empty()) patch[kTokenKey] = std::string(token);
	const settings::Values values = database.with([&](db::Database& db) {
		if (!patch.empty()) settings::save(db, patch);
		return settings::load(db);
	});
	return http::json_reply(Json::object({ { "ok", true }, { "config", shown(values) }, { "token_set", !token_from(values, env).empty() } }));
}

Reply refused(const char* reason) {
	return http::json_reply(Json::object({ { "ok", false }, { "error", reason }, { "reason", reason } }), 409);
}

Reply announce_text(Bot& bot, const RequestContext& ctx) {
	const std::string text = js::trimmed(http::read_json_object(ctx).at("text"));
	if (text.empty()) return http::error_reply("text required", 400);
	if (!bot.announce(text)) return refused("Discord に投稿できませんでした (Bot か、この投稿が切ってあるか、断られました)");
	return http::json_reply(Json::object({ { "ok", true } }));
}

Reply post_recommendations_now(Bot& bot) {
	const PostedRecommendations posted = bot.post_recommendations();
	if (!posted.is_ok) return refused("bot not ready or generation failed");
	return http::json_reply(Json::object({ { "ok", true }, { "count", posted.count } }));
}

}

http::Routes routes(db::SharedDatabase& database, Bot& bot, const EnvLookup& env) {
	return {
		portus::RouteDef("GET", "/api/discord/config", [&database, env](RequestContext&) { return show_config(database, env); }),
		portus::RouteDef("PATCH", "/api/discord/config", [&database, env](RequestContext& ctx) { return change_config(database, env, ctx); }),
		portus::RouteDef("POST", "/api/discord/recommend/post-now", [&bot](RequestContext&) { return post_recommendations_now(bot); }),
		portus::RouteDef("POST", "/api/discord/announce", [&bot](RequestContext& ctx) { return announce_text(bot, ctx); }),
	};
}

}
