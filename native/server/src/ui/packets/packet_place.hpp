// Domain: web-frontend
#pragma once
//ユーザーアプリ > 通信の記録 の、いま見ている所
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::packet_screen {

inline constexpr const char* kPath = "/ui/userapps/packets";

struct PacketPlace {
	std::string view;			//"out"・"in"・"apps"
	std::string adapter;		//差し込み口の番号。空なら、いちばん多いもの
	std::string minutes;		//直近の何分か。空なら、記録の全部
	std::string search;
	std::string only;			//"new" (まだ登録していない相手)・"unnamed" (サービスの分からない相手)。空なら全部
	std::string live;			//"1" なら、10 秒ごとに見直す
	std::string opened;			//右に開いている宛先かプロセス

	[[nodiscard]] static PacketPlace of(const Visit& visit);
	[[nodiscard]] std::string address() const;
	[[nodiscard]] PacketPlace with_view(std::string next) const;		//見方だけを替える。プロセスごとの期間と記録の期間は選べるものが違うので、戻す
	[[nodiscard]] PacketPlace with_opened(std::string key) const;
	[[nodiscard]] PacketPlace with_live(bool is_on) const;
	[[nodiscard]] bool shows_processes() const { return view == "apps"; }
};

}
