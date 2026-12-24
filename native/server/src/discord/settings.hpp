// Domain: discord-integration
#pragma once
//Discord の設定 (server/discord/settings.ts)。token だけは、画面にもログにも出さない
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "config.hpp"
#include "settings/store.hpp"

namespace memoria::server::discord {

inline constexpr const char* kTokenKey = "features.discord.bot_token";

struct Settings {
	bool is_enabled = false;		//自分で入れるまで動かさない
	std::string self_user_id;		//記録と操作の相手にする自分の番号。ほかの人のものを混ぜないために要る
	std::string guild_id;			//使うサーバー
	bool captures_messages = true;
	bool captures_presence = true;
	bool captures_voice = true;
	bool captures_reactions = true;
	bool uses_ai = true;
	bool mentions_self = true;
	bool announces = true;
	bool handles_tasks = true;
	bool handles_memos = true;
	bool handles_bookmarks = true;
	bool handles_meals = true;
	bool handles_recommendations = true;
	bool shows_monitor = true;
	bool posts_news = true;
	bool posts_briefing = true;

	[[nodiscard]] bool is_self(const std::string& user_id) const { return !self_user_id.empty() && user_id == self_user_id; }
};

[[nodiscard]] Settings settings_from(const settings::Values& values);
//画面に返す形
[[nodiscard]] portus::Json to_json(const Settings& settings);

//Bot の token。設定に無ければ環境変数 MEMORIA_DISCORD_BOT_TOKEN。無ければ空
[[nodiscard]] std::string token_from(const settings::Values& values, const EnvLookup& env);

//起動できない理由。起動できるなら空
[[nodiscard]] std::string missing_setting(const settings::Values& values, const EnvLookup& env);

//"HH:MM"。違う形なら nullopt
struct Clock {
	int hour = 0;
	int minute = 0;
	bool operator==(const Clock&) const = default;
};
[[nodiscard]] std::optional<Clock> read_clock(const std::string& written);

}
