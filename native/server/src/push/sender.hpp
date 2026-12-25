// Domain: service-runtime
#pragma once
//登録された端末のすべてへ知らせを送る (server/push.ts の sendPushToAll)
#include <functional>
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>
#include <portus/push.hpp>
#include <portus/thread_pool.hpp>

#include "db/shared_database.hpp"
#include "push/delivery.hpp"
#include "push/notice.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::push {

struct SenderDeps {
	db::SharedDatabase& database;
	portus::VapidKeys keys;
	Post post;
	runtime::StopFlag stop;
	portus::Logger log;
};

class Sender {
public:
	explicit Sender(SenderDeps deps);

	//画面が購読を作るときに使う公開鍵
	[[nodiscard]] const std::string& public_key() const { return deps_.keys.public_key; }

	//payload は端末の service worker がそのまま読む。8 台ずつ並べて送り、届かなくなった購読は止める。
	//戻り値は { sent, revoked, errors: [{ id, status, message }] }。停止は runtime::Stopped
	[[nodiscard]] portus::Json send_to_all(const portus::Json& payload) const;

	//裏で送る。待たせず、例外も投げない (Notify の形)
	void notify(const Notice& notice);

private:
	void send_and_log(const Notice& notice) const;

	const SenderDeps deps_;
	portus::ThreadPool worker_;		//最後に置く (破棄のときに、送っている途中のものが終わるのを待つ)
};

}
