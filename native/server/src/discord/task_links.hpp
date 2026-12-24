// Domain: discord-integration
#pragma once
//どの発言から、どのタスクを作ったか (server/discord/task-link.ts)。返信・リアクション・ボタンで済みにするときに引く
#include <optional>
#include <string>

#include "db/schema/schema.hpp"

namespace memoria::server::discord {

struct TaskLink {
	double task_id = 0;
	std::string source_channel_id;
	std::string source_message_id;
	std::string reply_message_id;		//知らせの返信が送れなかったなら空
	std::string created_at;
};

//同じタスク・同じ発言のものは置き換える。古いものは捨てる
void remember_link(db::Database& db, const TaskLink& link);
void forget_link(db::Database& db, double task_id);
[[nodiscard]] std::optional<TaskLink> link_of_source(db::Database& db, const std::string& message_id);
[[nodiscard]] std::optional<TaskLink> link_of_reply(db::Database& db, const std::string& message_id);

}
