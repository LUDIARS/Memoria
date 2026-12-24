// Domain: discord-integration
#pragma once
//決まったチャンネルへの投稿 (server/discord/notifier.ts)
#include <string>

#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "discord/messenger.hpp"

namespace memoria::server::discord {

struct Desk {
	db::SharedDatabase& database;
	Messenger& messenger;
	portus::Logger log;
};

//kind のチャンネルへ 1 通。届いたか。本人のほかへの呼びかけ (@) は展開しない
bool post(const Desk& desk, const std::string& kind, const std::string& text);
//#announce へ。設定で切ってあれば送らない
bool announce(const Desk& desk, const std::string& text);

}
