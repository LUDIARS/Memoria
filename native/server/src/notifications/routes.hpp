// Domain: service-runtime
#pragma once
//ほかのサービス (Actio など) から、利用者への知らせを受け取る口 (server/routes/notifications.ts)
#include <functional>
#include <string>
#include <variant>

#include <portus/json.hpp>

#include "chains/ledger.hpp"
#include "http/route_table.hpp"

namespace memoria::server::notifications {

//全部の端末へ送り、{ sent, revoked, errors } を返す。payload は端末へ渡す JSON そのもの。
//届かなくても例外は投げない。中身は WebPush の領域が入れる
//step があれば、端末ごとの単位を足しながら進める
using Deliver = std::function<portus::Json(const portus::Json& payload, chains::Step* step)>;

struct Rejection {
	std::string reason;
};
//要求の本文を確かめて、端末へ渡す JSON にする
[[nodiscard]] std::variant<portus::Json, Rejection> payload_of(const portus::Json& input);

//チェーンで送るときの操作と、その組み立て。形が違えば chains::Refusal。ほかのサービスからの頼みも、同じものを使う
[[nodiscard]] const chains::Operation& send_operation();
[[nodiscard]] chains::Order send_order(const Deliver& deliver, chains::Ledger& ledger, const portus::Json& input);

//POST /api/notifications。同じ request_id の 2 度目は、端末へ送らずに受け取ったと答える
[[nodiscard]] http::Routes routes(Deliver deliver, chains::Ledger& ledger);

}
