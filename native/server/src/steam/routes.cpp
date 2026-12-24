// Domain: activity-tracking
#include "steam/routes.hpp"

#include "http/reply.hpp"
#include "steam/store.hpp"

namespace memoria::server::steam {

using portus::Json;
using portus::RequestContext;
using portus::RouteDef;

http::Routes routes(db::SharedDatabase& database, Collector& collector) {
	return {
		RouteDef("GET", "/api/activity/steam/recent", [&database](RequestContext&) {
			return http::json_reply(Json::object({ { "items", database.with(latest_games) } }));
		}),
		RouteDef("POST", "/api/activity/steam/sample-now", [&collector](RequestContext&) { return http::json_reply(collector.sample()); }),
		RouteDef("POST", "/api/activity/steam/resolve-now", [&collector](RequestContext&) { return http::json_reply(collector.resolve_names()); }),
	};
}

}
