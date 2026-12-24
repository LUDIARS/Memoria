// Domain: feed-ingestion
#pragma once
//関東の運行情報の控え (server/rail-status/cache.ts)。相手へ聞くのは 5 分ごとに 1 回だけで、画面からの要求では聞かない
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "config.hpp"
#include "rail_status/kanto_page.hpp"
#include "runtime/periodic_task.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::rail_status {

using LoadPage = std::function<KantoPage()>;
//Yahoo! のページを取って読む
[[nodiscard]] LoadPage kanto_page_loader(EnvLookup env, runtime::StopFlag stop);

//Thread-safety: thread-safe。取りに行く間は鍵を持たない。stop は取り直しの中から呼ばない
class Board {
public:
	using Clock = std::function<std::int64_t()>;		//今の時刻 (ミリ秒)
	Board(LoadPage load, portus::Logger log, Clock now_ms);

	//すぐに 1 回、その後は 5 分ごとに取り直す
	void start();
	void stop() { task_.stop(); }

	//取れなければ前の控えを残し、古いと印を付ける
	void refresh();
	[[nodiscard]] portus::Json state() const;

private:
	void replace(KantoPage page);

	const LoadPage load_;
	const portus::Logger log_;
	const Clock now_ms_;
	mutable std::mutex mutex_;
	const char* status_ = "pending";		//"ok"・"error"
	std::optional<std::int64_t> fetched_at_;
	KantoPage page_;
	runtime::PeriodicTask task_;
};

}
