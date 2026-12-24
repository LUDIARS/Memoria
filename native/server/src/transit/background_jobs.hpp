// Domain: transit-rides
#pragma once
//時計で動く移動の仕事: 駅の一覧の取り込みと、1 時間ごとの乗車の検出 (server/lib/scheduler.ts の startTransitDetectionInterval)
#include <portus/log.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "runtime/periodic_task.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::transit {

class BackgroundJobs {
public:
	BackgroundJobs(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop, portus::Logger log);

	void start();
	//動いているものを待つ。App の停止の印を立ててから呼ぶ
	void stop();

private:
	runtime::PeriodicTask station_import_;
	runtime::PeriodicTask detection_;
};

}
