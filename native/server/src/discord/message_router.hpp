// Domain: discord-integration
#pragma once
//自分の発言を、チャンネルか中身に合わせて、タスク・メモ・しおり・食事として登録する (server/discord/message-router.ts)
#include <portus/json.hpp>

#include "discord/channel_book.hpp"
#include "discord/own_api.hpp"
#include "discord/posts.hpp"
#include "discord/recommendations.hpp"
#include "llm/runner.hpp"

namespace memoria::server::discord {

struct RouterDeps {
	Desk desk;
	const ChannelBook& channels;
	const OwnApi& api;
	llm::Runner& llm;
	RecommendationMaker recommendations;
};

//最初の http(s) の番地。無ければ空
[[nodiscard]] std::string first_web_address(const std::string& text);

//MESSAGE_CREATE。Memoria のチャンネルの、自分の発言だけを扱う。LLM や登録の返事を待つ
void handle_message(const RouterDeps& deps, const portus::Json& message);
//MESSAGE_REACTION_ADD。タスクにした発言へ自分がチェックを付けたら、済みにする
void handle_reaction(const RouterDeps& deps, const portus::Json& reaction);

//ボタンの番号の頭。続きはタスクの番号
inline constexpr const char* kFinishTaskButton = "memoria_task_done:";

}
