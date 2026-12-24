// Domain: home-presence-notice
#pragma once
//Discord の知らせのきっかけのうち、位置のもの (帰宅・出発) を、ここの決まりへ 1 回だけ移す (server/home-presence/migrate-gps-triggers.ts)
#include <cstddef>

#include "db/schema/schema.hpp"

namespace memoria::server::home_presence {

//移した数。済んでいれば何もしない
std::size_t move_gps_triggers(db::Database& db);

}
