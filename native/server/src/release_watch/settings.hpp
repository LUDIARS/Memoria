// Domain: release-watch
#pragma once
//更新の監視の設定と、最後に作った一覧。どちらも app_settings に JSON で置く
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "release_watch/release.hpp"

namespace memoria::server::release_watch {

//設定が無ければ既定のもの。読めない・形が違うなら std::runtime_error
[[nodiscard]] portus::Json load_config(db::Database& db);
//check_config を通ったものを書き、書いたものを返す
portus::Json save_config(db::Database& db, const portus::Json& config);

//config の sources の 1 つ
[[nodiscard]] Source read_source(const portus::Json& written);
[[nodiscard]] bool has_source(const portus::Json& config, std::string_view id);

//最後の一覧。無いか、形が違えば null
[[nodiscard]] portus::Json load_digest(db::Database& db);
void save_digest(db::Database& db, const portus::Json& digest);

}
