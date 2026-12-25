// Domain: usage-trends
#include "trends/routes.hpp"

#include <functional>
#include <memory>
#include <utility>

#include <portus/util.hpp>

#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "trends/bookmarks.hpp"
#include "trends/github.hpp"
#include "trends/gps_walking.hpp"
#include "trends/keywords.hpp"
#include "trends/visited_domains.hpp"
#include "trends/work_hours.hpp"

namespace memoria::server::trends {

using portus::Json;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kDefaultDays = 30;
constexpr double kDefaultCompareDays = 7;

const chains::Operation kGithub{ .number = 0x1828, .root = "github-trend", .timeout_ms = 90'000, .lane = "github-trend", .max_running = 2, .is_read_only = true };

using Read = std::function<Json(db::SharedDatabase&, double days)>;

//DB だけで済む集計
Read in_database(Json (*read)(db::Database&, double days)) {
	return [read](db::SharedDatabase& database, double days) { return database.with([&](db::Database& db) { return read(db, days); }); };
}

Read in_database(Json (*read)(db::Database&, double days, std::int64_t now_ms)) {
	return [read](db::SharedDatabase& database, double days) { return database.with([&](db::Database& db) { return read(db, days, portus::now_ms()); }); };
}

//時間の掛かる集計は、行を読んだら DB の鍵を離してから行う
Json read_visited_domains(db::SharedDatabase& database, double days) {
	return visited_domains(database.with([&](db::Database& db) { return visited_pages(db, days); }));
}

Json read_keywords(db::SharedDatabase& database, double days) {
	return keywords(database.with([&](db::Database& db) { return recent_titles(db, days); }));
}

Json read_gps_walking(db::SharedDatabase& database, double days) {
	const std::int64_t now = portus::now_ms();
	std::vector<Place> places;
	const std::vector<GpsFix> fixes = database.with([&](db::Database& db) {
		places = registered_places(db);
		return recent_fixes(db, days, now);
	});
	return gps_walking(fixes, places, days, now);
}

}

http::Routes routes(db::SharedDatabase& database, const EnvLookup& env, runtime::StopFlag stop, chains::Ledger& ledger) {
	const auto trend = [&database](const char* path, double default_days, Read read) {
		return RouteDef("GET", path, [&database, default_days, read = std::move(read)](RequestContext& ctx) {
			return http::json_reply(Json::object({ { "items", read(database, http::days_query(ctx, default_days)) } }));
		});
	};
	const auto github = std::make_shared<GithubTrend>(database, env, std::move(stop));
	return {
		trend("/api/trends/categories", kDefaultDays, in_database(top_categories)),
		trend("/api/trends/category-diff", kDefaultCompareDays, in_database(category_changes)),
		trend("/api/trends/timeline", kDefaultDays, in_database(timeline)),
		trend("/api/trends/domains", kDefaultDays, in_database(opened_domains)),
		trend("/api/trends/visit-domains", kDefaultDays, read_visited_domains),
		trend("/api/trends/work-hours", kDefaultDays, in_database(work_hours)),
		trend("/api/trends/keywords", kDefaultDays, read_keywords),
		trend("/api/trends/gps-walking", kDefaultDays, read_gps_walking),
		RouteDef("GET", "/api/trends/github", [github](RequestContext& ctx) { return http::json_reply(github->read(http::days_query(ctx, kDefaultDays))); }),
		chains::chain_only("/api/trends/github", kGithub, [github, &ledger](const RequestContext&, const Json& params) {
			const double days = http::days_param(params, kDefaultDays);
			return chains::Order{ js::to_string(days), [github, &ledger, days](const chains::WorkPtr& work) {
				ledger.run_in_background(work, [github, days](chains::Step& step) { return github->read_in_units(days, step); });
			} };
		}, ledger),
		RouteDef("GET", "/api/categories", [&database](RequestContext&) {
			return http::json_reply(Json::object({ { "items", database.with(all_categories) } }));
		}),
	};
}

}
