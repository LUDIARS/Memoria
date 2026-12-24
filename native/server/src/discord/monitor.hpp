// Domain: discord-integration
#pragma once
//#monitor の状態のカード (server/discord/monitor.ts)。1 つのメッセージを 1 分ごとに書き直す
#include <cstdint>
#include <functional>

#include "discord/posts.hpp"

namespace memoria::server::discord {

//今日が期限か、期限の過ぎたタスクの数。Actio の返事を待つ。分からなければ std::exception
using CountDueTasks = std::function<std::size_t(std::int64_t now_ms)>;

void refresh_monitor(const Desk& desk, const CountDueTasks& count_due_tasks, std::int64_t now_ms);

}
