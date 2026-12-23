#pragma once
//日記 (/api/diary*) と週報 (/api/weekly*)
#include "config.hpp"
#include "db/shared_database.hpp"
#include "diary/entries.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::diary {

struct RouteDeps {
	db::SharedDatabase& database;
	const Entries& entries;
	EnvLookup env;
	runtime::StopFlag stop;
};

//外部節の経路 (section_routes) も含む
[[nodiscard]] http::Routes routes(RouteDeps deps);

}
