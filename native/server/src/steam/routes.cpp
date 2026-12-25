// Domain: activity-tracking
#include "steam/routes.hpp"

#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "steam/store.hpp"

namespace memoria::server::steam {

using portus::Json;
using portus::RequestContext;
using portus::RouteDef;

namespace {

const chains::Operation kSnapshot{ .number = 0x1060, .root = "steam-snapshot", .timeout_ms = 20'000, .lane = kSnapshotLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kNames{ .number = 0x1061, .root = "steam-names", .timeout_ms = 340'000, .lane = kNamesLane, .is_same_machine_only = true, .is_durable = true };

}

http::Routes routes(db::SharedDatabase& database, Collector& collector, chains::Ledger& ledger) {
	return {
		RouteDef("GET", "/api/activity/steam/recent", [&database](RequestContext&) {
			return http::json_reply(Json::object({ { "items", database.with(latest_games) } }));
		}),
		chains::with_chain({ "POST", "/api/activity/steam/sample-now", [&collector](RequestContext&) { return http::json_reply(collector.sample()); } }, kSnapshot, [&collector](const RequestContext&, const Json&) {
			return chains::Order{ kOnlyTarget, [&collector](const chains::WorkPtr& work) { collector.start_sample(work); } };
		}, ledger),
		chains::with_chain({ "POST", "/api/activity/steam/resolve-now", [&collector](RequestContext&) { return http::json_reply(collector.resolve_names()); } }, kNames, [&collector](const RequestContext&, const Json&) {
			return chains::Order{ kOnlyTarget, [&collector](const chains::WorkPtr& work) { collector.start_names(work); } };
		}, ledger),
	};
}

}
