// Domain: activity-tracking
#pragma once
//遊んだ時間の控え (steam_activity) と、番号から引いた名前 (steam_apps_cache)
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "steam/web_api.hpp"

namespace memoria::server::steam {

void add_snapshot(db::Database& db, const std::vector<PlayedGame>& games);

//ゲームごとの最新の控え。最近よく遊んだ順
[[nodiscard]] portus::Json latest_games(db::Database& db);

//まだ名前を引いていない番号。ストアに無かったものは 7 日おきにもう一度入る
[[nodiscard]] std::vector<double> unresolved_appids(db::Database& db, double limit);

void remember_app(db::Database& db, double appid, const StoreApp& app);
void remember_missing(db::Database& db, double appid);

}
