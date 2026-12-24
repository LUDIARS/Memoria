// Domain: discord-integration
#pragma once
//登録したタスクを知らせる文 (server/discord/notify/card.ts のうち、1 件のもの)
#include <cstdint>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::discord {

struct NewTask {
	std::string title;
	std::string details = {};
	portus::Json due_at = {};		//文字列か null
	portus::Json category = {};		//コンマ区切りの文字列か null
};

[[nodiscard]] std::string task_card(const NewTask& task, std::int64_t now_ms);

}
