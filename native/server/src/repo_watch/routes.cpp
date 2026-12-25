// Domain: concordia-integration
#include "repo_watch/routes.hpp"

#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "repo_watch/github_summary.hpp"
#include "repo_watch/refresher.hpp"
#include "repo_watch/repo_input.hpp"
#include "repo_watch/store.hpp"

namespace memoria::server::repo_watch {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kMaxItems = 50;
constexpr double kDefaultCommits = 10;
constexpr double kMaxCommits = 30;

const chains::Operation kCreate{ .number = 0x1820, .root = "repo-create", .timeout_ms = 65'000, .lane = kLane, .max_running = 4, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kRefresh{ .number = 0x1821, .root = "repo-refresh", .timeout_ms = 65'000, .lane = kLane, .max_running = 4, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kRefreshAll{ .number = 0x1822, .root = "repo-refresh-all", .timeout_ms = 610'000, .lane = kAllLane, .is_same_machine_only = true, .is_durable = true };

struct Deps {
	db::SharedDatabase& database;
	Refresher refresher;
	runtime::StopFlag stop;
};

Json all_cards(db::Database& db) {
	Json cards = Json::array();
	const Json rows = list(db);
	for (const Json& row : rows.items()) cards.push_back(card(db, row));
	return cards;
}

Json find_row(const Deps& deps, double id) {
	return deps.database.with([&](db::Database& db) { return find(db, id); });
}

double limit_query(const RequestContext& ctx, double max, double fallback) {
	return http::js_min(max, http::js_max(1, http::number_query_or(ctx, "limit", fallback)));
}

Reply show_all(const Deps& deps) {
	const bool has_token = !deps.refresher.token().empty();
	return http::json_reply(Json::object({
		{ "items", deps.database.with(all_cards) },
		{ "providers", Json::array({ Json::object({ { "key", "github" }, { "label", "GitHub" } }) }) },
		{ "token_set", has_token },
	}));
}

Reply add_repo(const Deps& deps, const RequestContext& ctx) {
	const auto [repo, error] = parse_repo_input(http::read_json_object(ctx).at("url").as_string());
	if (!repo) return http::error_reply(error, 400);
	const Json row = deps.database.with([&wanted = *repo](db::Database& db) {
		const std::optional<std::int64_t> id = add(db, wanted);
		return id ? find(db, static_cast<double>(*id)) : Json();
	});
	if (row.is_null()) return http::error_reply("登録済みです: " + repo->slug(), 409);
	return http::json_reply(Json::object({ { "item", deps.refresher.refresh(row) } }), 201);
}

Reply refresh_all(const Deps& deps) {
	deps.refresher.refresh_all();
	return http::json_reply(Json::object({ { "items", deps.database.with(all_cards) } }));
}

Reply show_commits(const Deps& deps, const Json& row, const RequestContext& ctx) {
	if (!is_on_github(row)) return http::json_reply(Json::object({ { "items", Json::array() }, { "error", unsupported(row) } }));
	const double limit = limit_query(ctx, kMaxCommits, kDefaultCommits);
	return http::json_reply(fetch_recent_commits(deps.refresher.client(deps.stop), slug_of(row), row.at("default_branch").as_string(), limit));
}

//経路の番号の行を読んでから action(行) へ渡す
template <class Action>
portus::Handler with_row(const Deps& deps, Action action) {
	return [deps, action = std::move(action)](RequestContext& ctx) {
		const double id = http::number_param(ctx, "id");
		if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
		const Json row = find_row(deps, id);
		return row.is_null() ? http::error_reply("not_found", 404) : action(deps, row, ctx);
	};
}

}

http::Routes routes(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop, chains::Ledger& ledger) {
	const Deps deps{ database, Refresher(database, ledger, std::move(env)), std::move(stop) };
	return {
		RouteDef("GET", "/api/repos", [deps](RequestContext&) { return show_all(deps); }),
		RouteDef("GET", "/api/repos/{id}/items", with_row(deps, [](const Deps& d, const Json& row, const RequestContext& ctx) {
			const double limit = limit_query(ctx, kMaxItems, kMaxItems);
			return http::json_reply(Json::object({ { "items", d.database.with([&](db::Database& db) { return items_of(db, row.at("id").as_number(), limit); }) } }));
		})),
		RouteDef("GET", "/api/repos/{id}/commits", with_row(deps, show_commits)),
		chains::with_chain(RouteDef("POST", "/api/repos", [deps](RequestContext& ctx) { return add_repo(deps, ctx); }), kCreate, [deps](const RequestContext&, const Json& params) {
			const auto [repo, error] = parse_repo_input(params.at("url").as_string());
			if (!repo) throw chains::invalid_argument(error);
			return chains::Order{ "add " + repo->slug(), [refresher = deps.refresher, wanted = *repo](const chains::WorkPtr& work) { refresher.start_add(wanted, work); } };
		}, ledger),
		RouteDef("DELETE", "/api/repos/{id}", [deps](RequestContext& ctx) {
			const double id = http::number_param(ctx, "id");
			if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
			return http::json_reply(Json::object({ { "ok", deps.database.with([&](db::Database& db) { return remove(db, id); }) } }));
		}),
		chains::with_chain(RouteDef("POST", "/api/repos/{id}/refresh", with_row(deps, [](const Deps& d, const Json& row, const RequestContext&) {
			return http::json_reply(Json::object({ { "item", d.refresher.refresh(row) } }));
		})), kRefresh, [deps](const RequestContext& ctx, const Json&) {
			const double id = http::number_param(ctx, "id");
			if (!std::isfinite(id)) throw chains::invalid_argument("invalid id");
			const Json row = find_row(deps, id);
			if (row.is_null()) throw chains::not_found("not_found");
			return chains::Order{ js::to_string(row.at("id")), [refresher = deps.refresher, row](const chains::WorkPtr& work) { refresher.start_refresh(row, work); } };
		}, ledger),
		chains::with_chain(RouteDef("POST", "/api/repos/refresh", [deps](RequestContext&) { return refresh_all(deps); }), kRefreshAll, [deps](const RequestContext&, const Json&) {
			return chains::Order{ kAllTarget, [refresher = deps.refresher](const chains::WorkPtr& work) { refresher.start_refresh_all(work); } };
		}, ledger),
	};
}

}
