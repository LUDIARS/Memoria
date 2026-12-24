// Domain: browsing-history
#pragma once
//ドメイン辞書の口 (server/routes/domain.ts)
#include "domains/domain_jobs.hpp"
#include "http/route_table.hpp"

namespace memoria::server::domains {

[[nodiscard]] http::Routes routes(const DomainDeps& deps);

}
