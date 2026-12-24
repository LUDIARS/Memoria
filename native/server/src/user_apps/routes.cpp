// Domain: plugin-packages
#include "user_apps/routes.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "user_apps/trends.hpp"

namespace memoria::server::user_apps {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

using Apps = std::shared_ptr<const std::vector<AppEntry>>;

Json describe(const AppEntry& app) {
	return Json::object({
		{ "id", app.id }, { "name", app.name }, { "icon", app.icon }, { "description", app.description }, { "url", "/plugins/" + app.id }, { "status", app.is_open() ? "ready" : "inactive" },
	});
}

Reply list(const Apps& apps) {
	Json items = Json::array();
	for (const AppEntry& app : *apps) items.push_back(describe(app));
	return http::json_reply(Json::object({ { "ok", true }, { "plugins", std::move(items) } }));
}

//読み直すものは無いので、今の様子を返すだけ (画面の ⟳ が押せるように残す)
Reply reload(const Apps& apps, const RequestContext& ctx) {
	const auto app = std::ranges::find(*apps, http::text_param(ctx, "id"), &AppEntry::id);
	if (app == apps->end()) return http::json_reply(Json::object({ { "ok", false }, { "error", "unknown plugin" } }), 404);
	return http::json_reply(Json::object({ { "ok", true }, { "plugin", describe(*app) } }));
}

Reply show_trends(db::SharedDatabase& database, const RequestContext& ctx) {
	constexpr double kUsualPoints = 500;
	const TrendQuery query{
		.app_id = http::text_param(ctx, "id"), .series = http::text_query(ctx, "series"), .since = http::text_query(ctx, "since"), .limit = http::number_query(ctx, "limit", kUsualPoints),
	};
	return database.with([&](db::Database& db) {
		return http::json_reply(Json::object({ { "ok", true }, { "series", list_series(db, query.app_id) }, { "points", list_trends(db, query) } }));
	});
}

//アプリを配信元から足す仕組みは移していない。Node 版で配信元を決めていないときと同じ答えにして、画面に断りを出す
Reply refuse_catalog() {
	Reply reply = http::json_reply(Json::object({ { "ok", false }, { "error", "配信先はまだ設定されていません。保存済みのアプリは利用できます。" } }), 503);
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

}

http::Routes routes(db::SharedDatabase& database, std::vector<AppEntry> entries) {
	const Apps apps = std::make_shared<const std::vector<AppEntry>>(std::move(entries));
	return {
		portus::RouteDef("GET", "/api/plugin-packages/catalog", [](RequestContext&) { return refuse_catalog(); }),
		portus::RouteDef("GET", "/api/plugins", [apps](RequestContext&) { return list(apps); }),
		portus::RouteDef("POST", "/api/plugins/{id}/reload", [apps](RequestContext& ctx) { return reload(apps, ctx); }),
		portus::RouteDef("GET", "/api/plugins/{id}/trends", [&database](RequestContext& ctx) { return show_trends(database, ctx); }),
	};
}

}
