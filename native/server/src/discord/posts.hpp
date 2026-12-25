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

//kind のチャンネルへ 1 通。本人のほかへの呼びかけ (@) は展開しない。戻り値はメッセージの番号。
//行き先が無いか断られたら、理由の種類を持った chains::Failure (not-ready・turned-off・discord-unavailable)
[[nodiscard]] std::string send_to(const Desk& desk, const std::string& kind, const std::string& text);
//#announce へ。設定で切ってあれば turned-off
[[nodiscard]] std::string send_announcement(const Desk& desk, const std::string& text);

//上と同じで、送れたかだけを返す。理由は記録に残す
bool post(const Desk& desk, const std::string& kind, const std::string& text);
bool announce(const Desk& desk, const std::string& text);

}
