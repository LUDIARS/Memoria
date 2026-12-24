// Domain: transit-rides
#pragma once
//駅の一覧 (緯度と経度・路線) を HeartRails Express から取り込む (server/lib/transit-stations-seed.ts の seedStationsIfEmpty)
#include <portus/log.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::transit {

struct StationImportDeps {
	db::SharedDatabase& database;
	EnvLookup env;
	runtime::StopFlag stop;
	portus::Logger log;
};

//1 行でもあれば何もしない。全国の路線を 1 つずつ間を空けて聞くので、数分かかる
void import_stations_if_empty(const StationImportDeps& deps);

}
