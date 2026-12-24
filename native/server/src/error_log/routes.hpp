// Domain: error-log
#pragma once
#include <string>
#include <string_view>

#include <portus/http.hpp>
#include <portus/log.hpp>

#include "error_log/store.hpp"
#include "http/route_table.hpp"

namespace memoria::server::error_log {

//GET /api/error-log (同じ端末だけ)
[[nodiscard]] http::Routes routes(Store& store);

//ハンドラが ctx.state でこの印を真にした失敗は、もう記録してある (画面が中で呼んだ API の失敗など)
inline constexpr std::string_view kAlreadyRecorded = "failure_recorded";

//400 以上の応答を記録する層。いちばん外側に置く。記録に失敗しても元の応答はそのまま返す
[[nodiscard]] portus::Middleware capture_failures(Store& store);

//層を通らない応答の失敗を記録する (層を通るものは capture_failures が記録する)
void record_failure(Store& store, const std::string& method, std::string_view path, int status, const portus::Logger& log);

}
