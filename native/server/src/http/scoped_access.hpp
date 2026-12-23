#pragma once
//ブラウザの拡張や管理用の口: この PC の画面からか、決めた鍵を持つ要求だけを通す (server/lib/scoped-access.ts)
#include <string_view>

#include <portus/http.hpp>

#include "config.hpp"
#include "http/route_table.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::http {

enum class Scope { admin, bookmark };

[[nodiscard]] bool has_scoped_access(const RequestOrigin& request, std::string_view token, Scope scope, const EnvLookup& env);

//通さない要求には 403、JSON でない書き込みには 415 を返す
[[nodiscard]] Routes require_scope(Routes routes, Scope scope, EnvLookup env);

}
