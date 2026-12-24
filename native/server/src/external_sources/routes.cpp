// Domain: http-api
#include "external_sources/routes.hpp"

#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "settings/ingest_key.hpp"
#include "settings/store.hpp"

namespace memoria::server::external_sources {

using portus::Json;

namespace {

//1 行 1 列の SELECT の値。行が無ければ null
Json value_of(db::Database& db, const char* sql) {
	const Json row = db::select_one(db, sql);
	return row.members().empty() ? Json() : row.members().front().second;
}

Json location_stats(db::Database& db, const EnvLookup& env) {
	const Json last_day = value_of(db, "SELECT COUNT(*) FROM gps_locations WHERE recorded_at >= datetime('now','-1 day')");
	return Json::object({
		{ "configured", !settings::ingest_key(settings::load(db), env).value.empty() },
		{ "active", last_day.as_number() > 0 },
		{ "count_24h", last_day },
		{ "count_7d", value_of(db, "SELECT COUNT(*) FROM gps_locations WHERE recorded_at >= datetime('now','-7 days')") },
		{ "device_count", value_of(db, "SELECT COUNT(DISTINCT device_id) FROM gps_locations WHERE device_id IS NOT NULL AND recorded_at >= datetime('now','-7 days')") },
		{ "latest", value_of(db, "SELECT recorded_at FROM gps_locations ORDER BY recorded_at DESC LIMIT 1") },
	});
}

Json dns_stats(db::Database& db) {
	const Json last_day = value_of(db, "SELECT COUNT(*) FROM visit_events WHERE source IN ('dns','sni') AND visited_at >= datetime('now','-1 day')");
	const Json last_week = value_of(db, "SELECT COUNT(*) FROM visit_events WHERE source IN ('dns','sni') AND visited_at >= datetime('now','-7 days')");
	return Json::object({
		//送る側の設定は見えないので、近ごろ届いているかで判断する
		{ "configured", last_week.as_number() > 0 },
		{ "active", last_day.as_number() > 0 },
		{ "count_24h", last_day },
		{ "count_7d", last_week },
		{ "device_count", value_of(db, R"sql(
			SELECT COUNT(DISTINCT device_label) FROM visit_events
			WHERE source IN ('dns','sni') AND device_label IS NOT NULL
				AND visited_at >= datetime('now','-7 days'))sql") },
		{ "latest", value_of(db, "SELECT visited_at FROM visit_events WHERE source IN ('dns','sni') ORDER BY visited_at DESC LIMIT 1") },
		{ "recent", db::select_all(db, R"sql(
			SELECT visited_at, domain, device_label, device_os, source FROM visit_events
			WHERE source IN ('dns','sni')
			ORDER BY visited_at DESC LIMIT 20)sql") },
	});
}

}

http::Routes routes(db::SharedDatabase& database, const EnvLookup& env) {
	return { portus::RouteDef("GET", "/api/external/stats", [&database, env](portus::RequestContext&) {
		return database.with([&](db::Database& db) {
			return http::json_reply(Json::object({ { "location", location_stats(db, env) }, { "dns", dns_stats(db) } }));
		});
	}) };
}

}
