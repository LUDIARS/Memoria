// Domain: service-runtime
#pragma once
//待ち行列の様子を見る口 (/api/queue・/api/queue/items)
#include "http/route_table.hpp"
#include "jobs/queues.hpp"

namespace memoria::server::jobs {

[[nodiscard]] http::Routes routes(const Queues& queues);

}
