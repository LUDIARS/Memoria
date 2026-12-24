// Domain: personality-export
#pragma once
//性格の傾向を Voluptas へ渡す口 (server/routes/personality-export.ts)。入れてあるときだけ、集計した値だけを渡す
#include <functional>
#include <vector>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::personality {

struct RouteDeps {
	db::SharedDatabase& database;
	//タスク (目標も) の行。タスクの置き場へ聞きに行くので、DB の鍵を持たずに呼ぶ
	std::function<std::vector<portus::Json>()> tasks;
	std::function<portus::Json(db::Database& db, const std::string& start, const std::string& end)> diaries;
	std::function<portus::Json(db::Database& db, double limit)> activities;		//新しい順
};

[[nodiscard]] http::Routes routes(const RouteDeps& deps);

}
