// Domain: feed-ingestion
#pragma once
//ディグの経路 (server/routes/dig.ts)
#include <functional>

#include <portus/json.hpp>

#include "dig/dig_jobs.hpp"
#include "http/route_table.hpp"

namespace memoria::server::dig {

struct RouteDeps {
	DigDeps dig;
	//URL の配列をまとめてブックマークにする。戻り値は URL ごとの結果
	std::function<portus::Json(const portus::Json& urls)> save_urls;
};

[[nodiscard]] http::Routes routes(RouteDeps deps);

}
