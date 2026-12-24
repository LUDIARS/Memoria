// Domain: daily-briefing
#pragma once
#include "config.hpp"
#include "http/route_table.hpp"

namespace memoria::server::roadmap {

//GET /api/roadmaps (非公開) と GET /api/public-goals。元のファイルが無いときは 503 で理由を返す
[[nodiscard]] http::Routes routes(EnvLookup env);

}
