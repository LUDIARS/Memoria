// Domain: plugin-framework
#pragma once
//Chrome 拡張がどのページで何のボタンを出すかの決まり。app_settings の 1 つの値に JSON で持つ
#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::extension_rules {

//まだ無ければ既定を書き込んで返す
[[nodiscard]] portus::Json load(db::Database& db);
void save(db::Database& db, const portus::Json& rules);

//body にある並びだけを、形の合う項目に絞って入れ替える。無い並びは current のまま
[[nodiscard]] portus::Json merge(const portus::Json& current, const portus::Json& body);

//GET / PUT /api/extension/rules
[[nodiscard]] http::Routes routes(db::SharedDatabase& database);

}
