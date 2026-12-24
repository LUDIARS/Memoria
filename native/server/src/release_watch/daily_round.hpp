// Domain: release-watch
#pragma once
//毎日、設定した時刻を過ぎたら、更新の監視の相手を 1 度巡回する。失敗したら 30 分おいてやり直す
#include <cstdint>

#include <portus/log.hpp>

#include "release_watch/collector.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::release_watch {

class DailyRound {
public:
	DailyRound(db::SharedDatabase& database, Collector& collector, const portus::Logger& log);

	void start();
	void stop() { task_.stop(); }

private:
	void run();

	db::SharedDatabase& database_;
	Collector& collector_;
	std::int64_t last_attempt_ms_ = 0;		//run だけが触る
	runtime::PeriodicTask task_;			//上のものを使うので最後に置く
};

}
