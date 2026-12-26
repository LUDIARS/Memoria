// Domain: service-runtime
#pragma once
//チェーンの口。始めるのは各領域の POST、読むのと取り消すのは /api/chains の 2 本、続きは相乗りした WebSocket
#include <functional>
#include <optional>
#include <string>

#include <portus/http_websocket.hpp>

#include "chains/ledger.hpp"
#include "chains/operation.hpp"
#include "http/route_table.hpp"

namespace memoria::server::chains {

//要求から、始める要求の JSON (ctx と項目) を取り出す。ふつうの要求なら nullopt
using ReadStart = std::function<std::optional<std::string>(const portus::RequestContext&)>;

//今の口に、チェーンで始める形を足す。本文に ctx があればチェーンとして受け、無ければ今の答えを返す。
//条件 (同じ端末からだけ、鍵) は、この後で掛ければ両方に効く。ledger は、表より長く生かす
[[nodiscard]] portus::RouteDef with_chain(portus::RouteDef route, Operation operation, Prepare prepare, Ledger& ledger);
//本文が JSON でない口 (写真のフォーム)。read_start が、同じ中身なら同じ JSON を返す
[[nodiscard]] portus::RouteDef with_chain(portus::RouteDef route, Operation operation, Prepare prepare, Ledger& ledger, ReadStart read_start);

//今の口が GET か PATCH のもの。チェーンは本文を送るので、同じ path の POST で始める。ctx が無ければ、口が無いときと同じ 404
[[nodiscard]] portus::RouteDef chain_only(const char* path, Operation operation, Prepare prepare, Ledger& ledger);

//GET /api/chains/running、GET /api/chains/{chain}/{call}、POST /api/chains/{chain}/{call}/cancel
[[nodiscard]] http::Routes routes(Ledger& ledger);

//画面の WebSocket に、チェーンの続きを相乗りさせる (待ち受けは path を 1 つしか持てない)
[[nodiscard]] portus::WebSocketUpgradeOptions share_socket(portus::WebSocketUpgradeOptions options, Ledger& ledger);

}
