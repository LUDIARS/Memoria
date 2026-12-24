// Domain: transit-rides
#pragma once
//手元の一覧に無い駅を、Google の Places Autocomplete で探す (server/lib/transit-google.ts)
#include <string>

#include <portus/json.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::transit {

//[{ code: "place_id:…", name, secondary? }]。鍵が無い・失敗したら std::runtime_error
[[nodiscard]] portus::Json suggest_stations(const EnvLookup& env, const std::string& api_key, const std::string& name, const runtime::StopFlag& stop);

}
