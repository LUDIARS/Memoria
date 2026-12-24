// Domain: service-runtime
#pragma once
//WebPush の購読の表 (push_subscriptions)。端末ごとの届け先と鍵
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/push.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::push {

//画面から届いた購読。label と user_agent は、null なら前の値を残す
struct NewSubscription {
	portus::Json endpoint;
	portus::Json p256dh;
	portus::Json auth;
	portus::Json label;
	portus::Json user_agent;
};

struct ActiveSubscription {
	double id = 0;
	portus::PushSubscription target;
};

//同じ届け先がすでにあれば、止めたものも含めて使い直す。戻り値は行の番号
[[nodiscard]] portus::Json save_subscription(db::Database& db, const NewSubscription& sub);
//鍵 (p256dh・auth) は入れない
[[nodiscard]] portus::Json list_subscriptions(db::Database& db);
[[nodiscard]] bool remove_subscription(db::Database& db, double id);

[[nodiscard]] std::vector<ActiveSubscription> active_subscriptions(db::Database& db);
//もう届かない購読に印を付け、次から送らない
void revoke_subscription(db::Database& db, double id);

}
