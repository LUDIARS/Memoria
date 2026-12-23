#pragma once
#include <portus/http.hpp>

#include "error_log/store.hpp"
#include "http/route_table.hpp"

namespace memoria::server::error_log {

//GET /api/error-log (同じ端末だけ)
[[nodiscard]] http::Routes routes(Store& store);

//400 以上の応答を記録する層。いちばん外側に置く。記録に失敗しても元の応答はそのまま返す
[[nodiscard]] portus::Middleware capture_failures(Store& store);

}
