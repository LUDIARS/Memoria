// Domain: location-and-presence
#pragma once
//届いた位置の受け口。どこから届いても (HTTP・MQTT・WiFi)、書いて、画面へ流して、続きの処理へ渡す
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "locations/fix.hpp"
#include "locations/live_feed.hpp"

namespace memoria::server::locations {

//新しい点を書いたあとに呼ぶ処理 (場所の名前・乗車・在宅の判定など)。届けた端末を待たせるので、長い仕事は自分で裏へ回す。
//投げた例外は記録して、次の処理へ進む
using Follower = std::function<void(std::int64_t id, const Fix& fix)>;

class Inbox {
public:
	Inbox(db::SharedDatabase& database, LiveFeed& feed, portus::Logger log) : database_(database), feed_(feed), log_(std::move(log)) {}

	//受け始める前に足す
	void follow(Follower follower) { followers_.push_back(std::move(follower)); }

	//もうある点 (Outcome::duplicate) は、流さず渡さない
	Stored accept(const Fix& fix);

private:
	db::SharedDatabase& database_;
	LiveFeed& feed_;
	portus::Logger log_;
	std::vector<Follower> followers_;
};

}
