// Domain: discord-integration
#include "discord/settings.hpp"

#include <string_view>

#include <portus/text.hpp>

namespace memoria::server::discord {

using portus::Json;

Settings settings_from(const settings::Values& values) {
	const auto is_on = [&](const char* name) { return values.flag(std::string("features.discord.") + name, true); };
	return {
		.is_enabled = values.flag("features.discord.enabled", false),
		.self_user_id = values.text("features.discord.self_user_id"),
		.guild_id = values.text("features.discord.guild_id"),
		.captures_messages = is_on("capture.message"),
		.captures_presence = is_on("capture.presence"),
		.captures_voice = is_on("capture.voice"),
		.captures_reactions = is_on("capture.reaction"),
		.uses_ai = is_on("ai_process"),
		.mentions_self = is_on("mention_notify"),
		.announces = is_on("announce"),
		.handles_tasks = is_on("autoproc.task"),
		.handles_memos = is_on("autoproc.memo"),
		.handles_bookmarks = is_on("autoproc.bookmark"),
		.handles_meals = is_on("autoproc.meal"),
		.handles_recommendations = is_on("autoproc.recommend"),
		.shows_monitor = is_on("monitor"),
		.posts_news = is_on("news"),
		.posts_briefing = is_on("briefing"),
	};
}

Json to_json(const Settings& settings) {
	return Json::object({
		{ "enabled", settings.is_enabled }, { "selfUserId", settings.self_user_id }, { "guildId", settings.guild_id },
		{ "captureMessage", settings.captures_messages }, { "capturePresence", settings.captures_presence },
		{ "captureVoice", settings.captures_voice }, { "captureReaction", settings.captures_reactions },
		{ "aiProcess", settings.uses_ai }, { "mentionNotify", settings.mentions_self }, { "announce", settings.announces },
		{ "autoTask", settings.handles_tasks }, { "autoMemo", settings.handles_memos }, { "autoBookmark", settings.handles_bookmarks },
		{ "autoMeal", settings.handles_meals }, { "autoRecommend", settings.handles_recommendations },
		{ "monitor", settings.shows_monitor }, { "news", settings.posts_news }, { "briefing", settings.posts_briefing },
	});
}

std::string token_from(const settings::Values& values, const EnvLookup& env) {
	const std::string saved = values.text(kTokenKey);
	return saved.empty() ? env("MEMORIA_DISCORD_BOT_TOKEN").value_or("") : saved;
}

std::string missing_setting(const settings::Values& values, const EnvLookup& env) {
	const Settings settings = settings_from(values);
	if (!settings.is_enabled) return "disabled";
	if (token_from(values, env).empty()) return "Bot token 未設定";
	if (settings.self_user_id.empty()) return "self_user_id 未設定";
	if (settings.guild_id.empty()) return "guild_id 未設定";
	return "";
}

std::optional<Clock> read_clock(const std::string& written) {
	constexpr int kLastHour = 23;
	constexpr int kLastMinute = 59;
	const std::string_view text = portus::ecma_trim(written);
	const std::size_t colon = text.find(':');
	if ((colon != 1 && colon != 2) || text.size() != colon + 3) return std::nullopt;
	const auto number = [](std::string_view digits) {
		int value = 0;
		for (const char digit : digits) {
			if (digit < '0' || digit > '9') return -1;
			value = value * 10 + (digit - '0');
		}
		return value;
	};
	const Clock clock{ number(text.substr(0, colon)), number(text.substr(colon + 1)) };
	const bool is_valid = clock.hour >= 0 && clock.hour <= kLastHour && clock.minute >= 0 && clock.minute <= kLastMinute;
	return is_valid ? std::optional(clock) : std::nullopt;
}

}
