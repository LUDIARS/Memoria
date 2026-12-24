// Domain: discord-integration
#include "discord/layout.hpp"

#include <vector>

namespace memoria::server::discord {

namespace {

constexpr const char* kCategoryName = "Memoria";

std::string key_of(const std::string& kind) {
	return "discord.channel." + kind + "_id";
}

//切ってある働きのチャンネルは作らない
std::vector<std::string> wanted_channels(const Settings& settings) {
	std::vector<std::string> kinds = { "activity" };
	if (settings.handles_tasks) kinds.emplace_back("task");
	if (settings.handles_memos) kinds.emplace_back("memo");
	if (settings.handles_bookmarks) kinds.emplace_back("bookmark");
	if (settings.handles_meals) kinds.emplace_back("meal");
	if (settings.handles_recommendations) kinds.emplace_back("recommend");
	if (settings.announces) kinds.emplace_back("announce");
	if (settings.shows_monitor) kinds.emplace_back("monitor");
	if (settings.posts_news) kinds.emplace_back("news");
	if (settings.posts_briefing) kinds.emplace_back("briefing");
	return kinds;
}

struct Wanted {
	std::string key;		//番号を残す設定の名前
	std::string name;
	int type = kTextChannel;
	std::optional<std::string> parent_id;
};

std::string ensure(db::SharedDatabase& database, Messenger& messenger, const ChannelBook& channels, const std::string& guild_id, const Wanted& wanted) {
	const std::string saved = database.with(settings::load).text(wanted.key);
	if (const std::optional<Channel> known = channels.find(saved); known && known->guild_id == guild_id && known->type == wanted.type) return saved;
	const std::optional<Channel> existing = channels.find_named(guild_id, wanted.type, wanted.name, wanted.parent_id);
	const std::string id = existing ? existing->id : messenger.create_channel(guild_id, wanted.name, wanted.type, wanted.parent_id);
	database.with([&](db::Database& db) { settings::save(db, { { wanted.key, id } }); });
	return id;
}

}

std::string channel_id_for(const settings::Values& values, const std::string& kind) {
	return values.text(key_of(kind));
}

void ensure_layout(db::SharedDatabase& database, Messenger& messenger, const ChannelBook& channels) {
	const Settings settings = settings_from(database.with(settings::load));
	const std::string category = ensure(database, messenger, channels, settings.guild_id, { kCategoryKey, kCategoryName, kCategory, std::nullopt });
	for (const std::string& kind : wanted_channels(settings)) ensure(database, messenger, channels, settings.guild_id, { key_of(kind), kind, kTextChannel, category });
}

}
