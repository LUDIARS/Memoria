// Domain: service-runtime
#pragma once
//ほかのサービス (Actio など) から、利用者への知らせを受け取る口 (server/routes/notifications.ts)
#include <cstddef>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <variant>

#include <portus/json.hpp>

#include "http/route_table.hpp"

namespace memoria::server::notifications {

//全部の端末へ送り、{ sent, revoked, errors } を返す。payload は端末へ渡す JSON そのもの。
//届かなくても例外は投げない。中身は WebPush の領域が入れる
using Deliver = std::function<portus::Json(const portus::Json& payload)>;

struct Rejection {
	std::string reason;
};
//要求の本文を確かめて、端末へ渡す JSON にする
[[nodiscard]] std::variant<portus::Json, Rejection> payload_of(const portus::Json& input);

//受け取った知らせの request_id。頼んだ側が答えを受け取れずに出し直しても、端末へは 1 回だけ送る。
//新しい順に limit 個まで覚え、再起動で忘れる。どのスレッドから呼んでもよい
class SeenRequests {
public:
	explicit SeenRequests(std::size_t limit) : limit_(limit) {}

	//初めてなら覚えて true
	[[nodiscard]] bool add(const std::string& id);
	//送れなかったので、出し直しを受け付ける
	void forget(const std::string& id);

private:
	const std::size_t limit_;
	std::mutex mutex_;
	std::deque<std::string> ids_;
};

//POST /api/notifications
[[nodiscard]] http::Routes routes(Deliver deliver);

}
