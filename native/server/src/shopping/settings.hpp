// Domain: shopping-search
#pragma once
//買い物の設定と、最後に集めた品の一覧 (app_settings の shopping.config と shopping.latest_digest)
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "shopping/source.hpp"

namespace memoria::server::shopping {

//保存したものが無ければ、始めの設定。壊れていれば std::runtime_error
[[nodiscard]] portus::Json load_config(db::Database& db);

//config は check_config を通ったもの。版が古ければ、まだ無い店を足してから書き、書いたものを返す
portus::Json save_config(db::Database& db, const portus::Json& config);

//使う設定の店だけ
[[nodiscard]] std::vector<Source> enabled_sources(const portus::Json& config);

//まだ無ければ null
[[nodiscard]] portus::Json load_digest(db::Database& db);
void save_digest(db::Database& db, const portus::Json& digest);

}
