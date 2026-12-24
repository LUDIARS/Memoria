// Domain: location-and-presence
#pragma once
//たまった位置を、後からまとめて圧縮する (server/db.ts の compressGpsHistory)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "locations/store.hpp"

namespace memoria::server::locations {

//止まっている間の点を、始めと終わりの 2 行だけにする。device_id が無ければ全部の端末。結果は端末ごとの数と合計
portus::Json compress_history(db::Database& db, const std::optional<std::string>& device_id, double threshold_m = kStationaryM);

}
