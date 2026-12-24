// Domain: tendentia-link
#pragma once
#include "config.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::tendentia {

//GET /api/tendentia/summary。相手は同じ端末の Tendentia (TENDENTIA_URL)、画面で開く場所は TENDENTIA_PUBLIC_URL
[[nodiscard]] http::Routes routes(const EnvLookup& env, const runtime::StopFlag& stop);

}
