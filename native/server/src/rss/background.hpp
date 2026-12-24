// Domain: feed-ingestion
#pragma once
//返事を待たせずに、裏でフィードを取り、記事を採点する。決まった間隔で全部を取りに行くのもここ (server/lib/scheduler.ts の startRssPollInterval)
#include <chrono>
#include <mutex>
#include <optional>

#include <portus/log.hpp>
#include <portus/thread_pool.hpp>

#include "db/shared_database.hpp"
#include "rss/collector.hpp"
#include "runtime/periodic_task.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::rss {

struct BackgroundDeps {
	db::SharedDatabase& database;
	Collector& collector;
	runtime::StopFlag stop;
	portus::Logger log;
};

//Thread-safety: visit_soon と score_soon は thread-safe。start と stop は main のスレッドだけが呼ぶ
class Background {
public:
	explicit Background(BackgroundDeps deps);

	//登録したばかりのフィードを取り、記事を採点する。待ちが溜まりすぎていれば、記録だけ残して捨てる (次の決まった回で取られる)
	void visit_soon(double feed_id);
	//採点していない記事を limit 件まで採点する。頼まれた分は 1 本にまとめるので、同じ記事を 2 度採点しない
	void score_soon(double limit);

	//決まった間隔で取りに行き始める。間隔は 1 分ごとに設定を読み直して決める
	void start();
	//動いている仕事を待つ。App の停止の印を立ててから呼ぶ
	void stop();

private:
	void visit_if_due();
	void score_requested();

	const BackgroundDeps deps_;
	std::optional<std::chrono::steady_clock::time_point> last_round_;
	std::mutex mutex_;
	double requested_scores_ = 0;
	runtime::PeriodicTask rounds_;
	runtime::PeriodicTask scoring_;		//頼まれたときに 1 回だけ動く
	portus::ThreadPool visits_;			//最後に置く (破棄のときに、動いている仕事が終わるのを待つ)
};

}
