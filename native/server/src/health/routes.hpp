// Domain: http-api
#pragma once
#include <string>

#include "http/route_table.hpp"

namespace memoria::server::health {

//GET /api/health と GET /api/metrics/memory (server/routes/metrics.ts)、GET /.well-known/corpus-service.json
[[nodiscard]] http::Routes routes(const std::string& version);
[[nodiscard]] http::Routes corpus_manifest_routes(const std::string& version);

}
