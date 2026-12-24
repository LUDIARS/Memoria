// Domain: feed-ingestion
#include "rss/routes.hpp"

#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "rss/articles.hpp"
#include "rss/interests.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kArticlesPerRescoring = 200;
constexpr std::size_t kMaxLabelUnits = 80;
constexpr std::size_t kMaxPromptUnits = 1000;

std::optional<double> optional_number(const RequestContext& ctx, std::string_view name) {
	return http::text_query(ctx, name) ? std::optional(http::number_query(ctx, name, 0)) : std::nullopt;
}

ArticleFilter read_filter(const RequestContext& ctx) {
	return {
		.feed_id = optional_number(ctx, "feed_id"), .category = http::text_query(ctx, "category"), .kind = http::text_query(ctx, "kind"),
		.min_score = optional_number(ctx, "min_score"), .is_unread_only = http::text_query(ctx, "unread") == "1", .is_starred_only = http::text_query(ctx, "starred") == "1",
		.is_by_score = http::text_query(ctx, "sort") == "score", .limit = http::number_query(ctx, "limit", 50), .offset = http::number_query(ctx, "offset", 0),
	};
}

//経路の番号の記事を読んでから action(番号, 行, 要求) へ渡す
template <class Action>
portus::Handler with_article(const RouteDeps& deps, Action action) {
	return [deps, action = std::move(action)](RequestContext& ctx) {
		const double id = http::number_param(ctx, "id");
		const Json article = deps.database.with([&](db::Database& db) { return find_article(db, id); });
		return article.is_null() ? http::error_reply("not found", 404) : action(deps, id, article, ctx);
	};
}

Reply set_read(const RouteDeps& deps, double id, const Json&, const RequestContext& ctx) {
	const Json read = http::read_json_object(ctx).at("read");
	const bool is_read = !read.is_bool() || read.as_bool();
	deps.database.with([&](db::Database& db) { mark_read(db, id, is_read); });
	return http::json_reply(Json::object({ { "ok", true }, { "id", id }, { "read", is_read } }));
}

//どちらにするかが書かれていなければ、今と逆にする
Reply set_starred(const RouteDeps& deps, double id, const Json& article, const RequestContext& ctx) {
	const Json starred = http::read_json_object(ctx).at("starred");
	const bool is_starred = starred.is_bool() ? starred.as_bool() : !js::truthy(article.at("starred"));
	deps.database.with([&](db::Database& db) { mark_starred(db, id, is_starred); });
	return http::json_reply(Json::object({ { "ok", true }, { "id", id }, { "starred", is_starred } }));
}

Json row_after(const RouteDeps& deps, double id) {
	return deps.database.with([&](db::Database& db) { return find_article(db, id); });
}

Reply score(const RouteDeps& deps, double id, const Json&, const RequestContext&) {
	const std::optional<double> score = deps.editor.score(id);
	return http::json_reply(Json::object({ { "ok", true }, { "id", id }, { "score", score ? Json(*score) : Json() }, { "article", row_after(deps, id) } }));
}

Reply summarize(const RouteDeps& deps, double id, const Json&, const RequestContext&) {
	const std::optional<std::string> summary = deps.editor.summarize(id);
	if (!summary) return http::error_reply("要約の生成に失敗しました", 502);
	return http::json_reply(Json::object({ { "ok", true }, { "id", id }, { "summary", *summary }, { "article", row_after(deps, id) } }));
}

Reply make_digest(const RouteDeps& deps) {
	const Json digest = deps.editor.make_digest();
	if (digest.is_null()) return http::error_reply("ダイジェストの素材になる記事がありません", 400);
	return http::json_reply(Json::object({ { "digest", digest } }));
}

Reply create_interest(const RouteDeps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	Interest interest{
		.label = slice_units(portus::ecma_trim(body.at("label").as_string()), kMaxLabelUnits),
		.prompt = slice_units(portus::ecma_trim(body.at("prompt").as_string()), kMaxPromptUnits),
	};
	if (interest.label.empty() || interest.prompt.empty()) return http::error_reply("label and prompt required", 400);
	if (const double weight = js::to_number(body.find("weight")); std::isfinite(weight)) interest.weight = weight;
	const double id = deps.database.with([&](db::Database& db) { return add_interest(db, interest); });
	return http::json_reply(Json::object({ { "id", id }, { "label", interest.label }, { "prompt", interest.prompt } }));
}

Reply edit_interest(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	const Json body = http::read_json_object(ctx);
	InterestPatch patch;
	if (body.at("label").is_string()) patch.label = slice_units(body.at("label").as_string(), kMaxLabelUnits);
	if (body.at("prompt").is_string()) patch.prompt = slice_units(body.at("prompt").as_string(), kMaxPromptUnits);
	if (const double weight = js::to_number(body.find("weight")); std::isfinite(weight)) patch.weight = weight;
	if (body.at("enabled").is_bool()) patch.enabled = body.at("enabled").as_bool();
	deps.database.with([&](db::Database& db) { update_interest(db, id, patch); });
	return http::json_reply(Json::object({ { "ok", true }, { "id", id } }));
}

Reply delete_interest(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	if (!deps.database.with([&](db::Database& db) { return remove_interest(db, id); })) return http::error_reply("not found", 404);
	return http::json_reply(Json::object({ { "ok", true }, { "id", id } }));
}

Reply post_to_discord(const RouteDeps& deps) {
	const DiscordPost posted = deps.post_to_discord();
	if (!posted.is_ok) return http::error_reply(posted.reason.empty() ? "Discord に投稿できませんでした (Bot 未接続?)" : posted.reason, 502);
	return http::json_reply(Json::object({ { "ok", true }, { "digestPosted", true }, { "trendingPosted", false } }));
}

}

http::Routes article_routes(const RouteDeps& deps) {
	return {
		RouteDef("GET", "/api/rss/articles", [deps](RequestContext& ctx) {
			const ArticleFilter filter = read_filter(ctx);
			return http::json_reply(Json::object({ { "items", deps.database.with([&](db::Database& db) { return list_articles(db, filter); }) } }));
		}),
		RouteDef("POST", "/api/rss/articles/{id}/read", with_article(deps, set_read)),
		RouteDef("POST", "/api/rss/articles/{id}/star", with_article(deps, set_starred)),
		RouteDef("POST", "/api/rss/articles/{id}/score", with_article(deps, score)),
		RouteDef("POST", "/api/rss/articles/{id}/summarize", with_article(deps, summarize)),
		RouteDef("GET", "/api/rss/digest", [deps](RequestContext&) { return http::json_reply(Json::object({ { "digest", deps.database.with(latest_digest) } })); }),
		RouteDef("POST", "/api/rss/digest", [deps](RequestContext&) { return make_digest(deps); }),
		RouteDef("POST", "/api/rss/discord-post", [deps](RequestContext&) { return post_to_discord(deps); }),
		RouteDef("GET", "/api/rss/interests", [deps](RequestContext&) { return http::json_reply(Json::object({ { "items", deps.database.with(list_interests) } })); }),
		RouteDef("POST", "/api/rss/interests", [deps](RequestContext& ctx) { return create_interest(deps, ctx); }),
		RouteDef("PATCH", "/api/rss/interests/{id}", [deps](RequestContext& ctx) { return edit_interest(deps, ctx); }),
		RouteDef("DELETE", "/api/rss/interests/{id}", [deps](RequestContext& ctx) { return delete_interest(deps, ctx); }),
		RouteDef("POST", "/api/rss/rescore", [deps](RequestContext&) {
			deps.database.with(reset_scores);
			deps.background.score_soon(kArticlesPerRescoring);
			return http::json_reply(Json::object({ { "ok", true }, { "queued", true } }));
		}),
	};
}

}
