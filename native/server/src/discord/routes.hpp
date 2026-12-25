// Domain: discord-integration
#pragma once
///api/discord/* (server/routes/discord.ts)。タスクの通知 (/notify-triggers) は移していない
#include "config.hpp"
#include "db/shared_database.hpp"
#include "discord/bot.hpp"
#include "http/route_table.hpp"

namespace memoria::server::discord {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, Bot& bot, const EnvLookup& env, chains::Ledger& ledger);

}
