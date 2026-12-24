// Domain: task-management
#include "staleness/routes.hpp"

#include <string>

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "js/coerce.hpp"

namespace memoria::server::staleness {

using portus::Json;

namespace {

//"最新-件数"。sql は latest と n の 2 列を返す
std::string signature(db::Database& db, const char* sql) {
	const Json row = db::select_one(db, sql);
	const Json& latest = row.at("latest");
	return js::to_string(latest.is_null() ? Json(0) : latest) + "-" + js::to_string(row.at("n"));
}

}

http::Routes routes(db::SharedDatabase& database) {
	return { portus::RouteDef("GET", "/api/staleness", [&database](portus::RequestContext&) {
		return http::json_reply(database.with([](db::Database& db) {
			return Json::object({
				{ "weather", signature(db, "SELECT MAX(fetched_at) AS latest, COUNT(*) AS n FROM weather_snapshots") },
				{ "transit_rides", signature(db, "SELECT MAX(id) AS latest, COUNT(*) AS n FROM transit_rides") },
				{ "served_at", portus::now_ms() },
			});
		}));
	}) };
}

}
