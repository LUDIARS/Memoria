// Domain: feed-ingestion
#pragma once
//ディグの経路 (server/routes/dig.ts)
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::dig {

struct RouteDeps {
	db::SharedDatabase& database;
	std::function<void(double id, const std::string& query, const std::string& engine, const std::optional<std::string>& theme)> enqueue;
	//URL の配列をまとめてブックマークにする。戻り値は URL ごとの結果
	std::function<portus::Json(const portus::Json& urls)> save_urls;
};

[[nodiscard]] http::Routes routes(RouteDeps deps);

}
