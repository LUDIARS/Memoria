// Domain: concordia-integration
#include "repo_watch/routes.hpp"

#include <chrono>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "github/api_client.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "repo_watch/github_summary.hpp"
#include "repo_watch/repo_input.hpp"
#include "repo_watch/store.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::repo_watch {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kItemsOnCard = 5;
constexpr double kMaxItems = 50;
constexpr double kDefaultCommits = 10;
constexpr double kMaxCommits = 30;
constexpr std::chrono::milliseconds kBetweenRepos{ 200 };		//GitHub の利用制限に当たらないように

struct Deps {
	db::SharedDatabase& database;
	EnvLookup env;
	runtime::StopFlag stop;
};

std::string github_token(const Deps& deps) {
	std::string token = deps.database.with(saved_github_token);
	return token.empty() ? deps.env("MEMORIA_GH_TOKEN").value_or("") : token;
}

github::ApiClient client_for(const Deps& deps) {
	return { .base = github::api_base(deps.env), .token = github_token(deps), .user_agent = "Memoria-repo-watch", .stop = deps.stop };
}

bool is_on_github(const Json& row) {
	return row.at("provider").as_string() == "github";
}

std::string unsupported(const Json& row) {
	return "未対応の provider: " + row.at("provider").as_string();
}

std::string slug_of(const Json& row) {
	return Repo{ row.at("owner").as_string(), row.at("name").as_string() }.slug();
}

Json card(db::Database& db, Json row) {
	row.set("items", items_of(db, row.at("id").as_number(), kItemsOnCard));
	return row;
}

Json all_cards(db::Database& db) {
	Json cards = Json::array();
	const Json rows = list(db);
	for (const Json& row : rows.items()) cards.push_back(card(db, row));
	return cards;
}

//取り直して控えを書き換える。戻り値は画面に出す形
Json refresh(const Deps& deps, const Json& row) {
	Summary summary;
	if (is_on_github(row)) summary = fetch_summary(client_for(deps), slug_of(row));
	else summary.columns.set("fetch_error", unsupported(row));
	const double id = row.at("id").as_number();
	return deps.database.with([&](db::Database& db) {
		save_summary(db, id, summary);
		const Json updated = find(db, id);
		return card(db, updated.is_null() ? row : updated);
	});
}

Json find_row(const Deps& deps, double id) {
	return deps.database.with([&](db::Database& db) { return find(db, id); });
}

double limit_query(const RequestContext& ctx, double max, double fallback) {
	return http::js_min(max, http::js_max(1, http::number_query_or(ctx, "limit", fallback)));
}

Reply show_all(const Deps& deps) {
	const bool has_token = !github_token(deps).empty();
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
	return http::json_reply(Json::object({ { "item", refresh(deps, row) } }), 201);
}

Reply refresh_all(const Deps& deps) {
	const Json rows = deps.database.with(list);
	for (const Json& row : rows.items()) {
		(void)refresh(deps, row);
		runtime::wait_for(kBetweenRepos, deps.stop);
	}
	return http::json_reply(Json::object({ { "items", deps.database.with(all_cards) } }));
}

Reply show_commits(const Deps& deps, const Json& row, const RequestContext& ctx) {
	if (!is_on_github(row)) return http::json_reply(Json::object({ { "items", Json::array() }, { "error", unsupported(row) } }));
	const double limit = limit_query(ctx, kMaxCommits, kDefaultCommits);
	return http::json_reply(fetch_recent_commits(client_for(deps), slug_of(row), row.at("default_branch").as_string(), limit));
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

http::Routes routes(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop) {
	const Deps deps{ database, std::move(env), std::move(stop) };
	return {
		RouteDef("GET", "/api/repos", [deps](RequestContext&) { return show_all(deps); }),
		RouteDef("GET", "/api/repos/{id}/items", with_row(deps, [](const Deps& d, const Json& row, const RequestContext& ctx) {
			const double limit = limit_query(ctx, kMaxItems, kMaxItems);
			return http::json_reply(Json::object({ { "items", d.database.with([&](db::Database& db) { return items_of(db, row.at("id").as_number(), limit); }) } }));
		})),
		RouteDef("GET", "/api/repos/{id}/commits", with_row(deps, show_commits)),
		RouteDef("POST", "/api/repos", [deps](RequestContext& ctx) { return add_repo(deps, ctx); }),
		RouteDef("DELETE", "/api/repos/{id}", [deps](RequestContext& ctx) {
			const double id = http::number_param(ctx, "id");
			if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
			return http::json_reply(Json::object({ { "ok", deps.database.with([&](db::Database& db) { return remove(db, id); }) } }));
		}),
		RouteDef("POST", "/api/repos/{id}/refresh", with_row(deps, [](const Deps& d, const Json& row, const RequestContext&) {
			return http::json_reply(Json::object({ { "item", refresh(d, row) } }));
		})),
		RouteDef("POST", "/api/repos/refresh", [deps](RequestContext&) { return refresh_all(deps); }),
	};
}

}
