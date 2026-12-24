// Domain: shopping-search
#pragma once
//毎日、設定した時刻を過ぎたら、買い物の一覧を 1 度作る。失敗したら 30 分おいてやり直す
#include <cstdint>

#include <portus/log.hpp>

#include "runtime/periodic_task.hpp"
#include "shopping/collector.hpp"

namespace memoria::server::shopping {

class DailyRefresh {
public:
	DailyRefresh(db::SharedDatabase& database, Collector& collector, const portus::Logger& log);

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
