// Domain: memo-and-diary
#pragma once
//日記 (/api/diary*) と週報 (/api/weekly*)
#include <cstddef>
#include <functional>
#include <string>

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
	std::function<void(const std::string& date, const std::string& improve)> enqueue_diary;
	std::function<void(const std::string& week_start)> enqueue_weekly;
	std::function<std::size_t()> queued_diary_jobs;		//日記の待ち行列に、いま残っている仕事の数
};

//外部節の経路 (section_routes) も含む
[[nodiscard]] http::Routes routes(RouteDeps deps);

}
