// Domain: daily-briefing
#pragma once
//決まった間隔でブリーフィングを送る (server/briefing/scheduler.ts)
#include <cstdint>

#include <portus/log.hpp>

#include "briefing/delivery.hpp"
#include "chains/ledger.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::briefing {

class Schedule {
public:
	Schedule(Materials materials, DiscordOutlet discord, chains::Ledger& chains, portus::Logger log);

	//50 秒後から 1 分ごとに見る
	void start();
	void stop() { task_.stop(); }

	//送る時間帯で、送り先があり、前に送ってから間隔が空いていれば送る
	void run_at(std::int64_t now_ms);

private:
	Materials materials_;
	DiscordOutlet discord_;
	chains::Ledger& chains_;
	portus::Logger log_;
	std::int64_t last_run_ms_ = 0;		//起動の直後は、間隔を待たずに送る
	runtime::PeriodicTask task_;
};

}
