// Domain: feed-ingestion
#pragma once
//ディグの経路 (server/routes/dig.ts)
#include "dig/dig_jobs.hpp"
#include "http/route_table.hpp"

namespace memoria::server::dig {

[[nodiscard]] http::Routes routes(DigDeps deps);

}
