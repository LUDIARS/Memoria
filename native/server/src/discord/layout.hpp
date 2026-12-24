// Domain: discord-integration
#pragma once
//"Memoria" のカテゴリと、使うチャンネルを用意する (server/discord/layout.ts)。番号は設定に残す
#include <string>

#include "db/shared_database.hpp"
#include "discord/messenger.hpp"
#include "discord/settings.hpp"

namespace memoria::server::discord {

inline constexpr const char* kCategoryKey = "discord.category_id";

//kind は "announce"・"task" など。まだ作っていなければ空
[[nodiscard]] std::string channel_id_for(const settings::Values& values, const std::string& kind);

//足りないものだけを作る。ほかのカテゴリのチャンネルには触らない
void ensure_layout(db::SharedDatabase& database, Messenger& messenger, const ChannelBook& channels);

}
