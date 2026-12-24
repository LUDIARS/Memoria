// Domain: activity-tracking
#include "activity/app_routes.hpp"

#include <cstddef>
#include <string>

#include <portus/util.hpp>

#include "activity/app_samples.hpp"
#include "activity/game_log.hpp"
#include "activity/sampling_settings.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "settings/store.hpp"

namespace memoria::server::activity {

using portus::Json;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kDefaultRecent = 50;
constexpr double kMaxRecent = 200;
constexpr std::size_t kDateLength = 10;		//"2026-01-02"

//無い・形が違うときは今日。Node 版と同じく UTC の今日なので、日本では朝 9 時まで前の日になる
std::string day_query(const RequestContext& ctx) {
	return http::date_query(ctx, "date").value_or(portus::iso_time(portus::now_ms()).substr(0, kDateLength));
}

//{ date, items }
RouteDef day_list(const char* path, db::SharedDatabase& database, Json (*read)(db::Database&, const std::string&)) {
	return RouteDef("GET", path, [&database, read](RequestContext& ctx) {
		const std::string date = day_query(ctx);
		return http::json_reply(Json::object({ { "date", date }, { "items", database.with([&](db::Database& db) { return read(db, date); }) } }));
	});
}

}

http::Routes app_routes(db::SharedDatabase& database, Samplers& samplers) {
	return {
		day_list("/api/activity/apps", database, app_totals_on),
		RouteDef("GET", "/api/activity/apps/recent", [&database](RequestContext& ctx) {
			const double limit = http::js_max(1, http::js_min(kMaxRecent, http::number_query(ctx, "limit", kDefaultRecent)));
			return http::json_reply(Json::object({ { "items", database.with([&](db::Database& db) { return recent_app_samples(db, limit); }) } }));
		}),
		RouteDef("POST", "/api/activity/apps/sample-now", [&database, &samplers](RequestContext&) {
			samplers.sample_app(manual_sample_seconds(database.with(settings::load)));
			return http::json_reply(Json::object({ { "ok", true } }));
		}),
		day_list("/api/activity/games", database, games_on),
		RouteDef("GET", "/api/activity/work-time", [&database](RequestContext& ctx) {
			const std::string date = day_query(ctx);
			return http::json_reply(database.with([&](db::Database& db) { return work_time_on(db, date); }));
		}),
		RouteDef("GET", "/api/activity/settings", [&database](RequestContext&) { return http::json_reply(sampling_view(database.with(settings::load))); }),
		RouteDef("PATCH", "/api/activity/settings", [&database, &samplers](RequestContext& ctx) {
			const settings::Patch patch = sampling_patch(http::read_json_object(ctx));
			if (!patch.empty()) {
				database.with([&](db::Database& db) { settings::save(db, patch); });
				samplers.configure();
			}
			return http::json_reply(sampling_view(database.with(settings::load)));
		}),
	};
}

}
