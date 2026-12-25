// Domain: feed-ingestion
#include "rss/routes.hpp"

#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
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

const chains::Operation kScore{ .number = 0x1803, .root = "rss-article-score", .timeout_ms = 35'000, .lane = kScoreLane, .max_running = 4, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kSummarize{ .number = 0x1804, .root = "rss-article-summarize", .timeout_ms = 60'000, .lane = kSummaryLane, .max_running = 4, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kMakeDigest{ .number = 0x1805, .root = "rss-digest", .timeout_ms = 95'000, .lane = kDigestLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kPostNews{ .number = 0x1806, .root = "rss-discord-post", .timeout_ms = 130'000, .lane = "rss-discord", .is_same_machine_only = true, .is_durable = true };
const chains::Operation kRescore{ .number = 0x1807, .root = "rss-rescore", .timeout_ms = 1'560'000, .lane = kRescoreLane, .is_same_machine_only = true, .is_durable = true };

const chains::Part kDigestPart{ .name = "digest", .failure = "llm-failed", .effect = portus::UnitEffect::committed };
const chains::Part kPostPart{ .name = "post", .failure = "discord-refused", .after = "digest", .effect = portus::UnitEffect::committed };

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

//経路の番号の記事に、start(番号, 仕事) を頼む
template <class Start>
chains::Prepare for_article(const RouteDeps& deps, Start start) {
	return [&database = deps.database, start = std::move(start)](const RequestContext& ctx, const Json&) {
		const double id = http::number_param(ctx, "id");
		if (database.with([&](db::Database& db) { return find_article(db, id); }).is_null()) throw chains::not_found("not found");
		return chains::Order{ js::to_string(id), [start, id](const chains::WorkPtr& work) { start(id, work); } };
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

//今日のまとめを用意してから、投稿する
Json carry_news(const RouteDeps& deps, chains::Step& step) {
	step.plan(kDigestPart);
	step.plan(kPostPart);
	const Json digest = step.run(kDigestPart, [&](chains::Step& unit) {
		Json out = deps.editor.todays_digest(unit);
		unit.result(Json::object({ { "date", out.at("date") } }));
		return out;
	});
	step.run(kPostPart, [&](chains::Step&) {
		const DiscordPost posted = deps.post_to_discord([&] { return digest; });
		if (posted.is_ok) return;
		if (posted.reason == "not_ready") throw chains::Failure("bot-not-ready", true, "Bot がつながっていません");
		if (!posted.reason.empty()) throw chains::Failure("news-disabled", false, posted.reason);
		throw chains::Failure("discord-refused", true, "Discord に投稿できませんでした", portus::UnitEffect::unknown);		//途中まで届いたかもしれない
	});
	return Json::object({ { "digestPosted", true }, { "trendingPosted", false } });
}

Reply post_to_discord(const RouteDeps& deps) {
	const DiscordPost posted = deps.post_to_discord([&editor = deps.editor] { return editor.todays_digest(); });
	if (!posted.is_ok) return http::error_reply(posted.reason.empty() ? "Discord に投稿できませんでした (Bot 未接続?)" : posted.reason, 502);
	return http::json_reply(Json::object({ { "ok", true }, { "digestPosted", true }, { "trendingPosted", false } }));
}

}

http::Routes article_routes(const RouteDeps& deps) {
	const Editor& editor = deps.editor;
	Collector& collector = deps.collector;
	return {
		RouteDef("GET", "/api/rss/articles", [deps](RequestContext& ctx) {
			const ArticleFilter filter = read_filter(ctx);
			return http::json_reply(Json::object({ { "items", deps.database.with([&](db::Database& db) { return list_articles(db, filter); }) } }));
		}),
		RouteDef("POST", "/api/rss/articles/{id}/read", with_article(deps, set_read)),
		RouteDef("POST", "/api/rss/articles/{id}/star", with_article(deps, set_starred)),
		chains::with_chain(RouteDef("POST", "/api/rss/articles/{id}/score", with_article(deps, score)), kScore,
			for_article(deps, [&editor](double id, const chains::WorkPtr& work) { editor.start_score(id, work); }), deps.chains),
		chains::with_chain(RouteDef("POST", "/api/rss/articles/{id}/summarize", with_article(deps, summarize)), kSummarize,
			for_article(deps, [&editor](double id, const chains::WorkPtr& work) { editor.start_summary(id, work); }), deps.chains),
		RouteDef("GET", "/api/rss/digest", [deps](RequestContext&) { return http::json_reply(Json::object({ { "digest", deps.database.with(latest_digest) } })); }),
		chains::with_chain(RouteDef("POST", "/api/rss/digest", [deps](RequestContext&) { return make_digest(deps); }), kMakeDigest, [&editor](const RequestContext&, const Json&) {
			return chains::Order{ kDigestTarget, [&editor](const chains::WorkPtr& work) { editor.start_digest(work); } };
		}, deps.chains),
		chains::with_chain(RouteDef("POST", "/api/rss/discord-post", [deps](RequestContext&) { return post_to_discord(deps); }), kPostNews, [deps](const RequestContext&, const Json&) {
			return chains::Order{ "news", [deps](const chains::WorkPtr& work) { deps.chains.run_in_background(work, [deps](chains::Step& step) { return carry_news(deps, step); }); } };
		}, deps.chains),
		RouteDef("GET", "/api/rss/interests", [deps](RequestContext&) { return http::json_reply(Json::object({ { "items", deps.database.with(list_interests) } })); }),
		RouteDef("POST", "/api/rss/interests", [deps](RequestContext& ctx) { return create_interest(deps, ctx); }),
		RouteDef("PATCH", "/api/rss/interests/{id}", [deps](RequestContext& ctx) { return edit_interest(deps, ctx); }),
		RouteDef("DELETE", "/api/rss/interests/{id}", [deps](RequestContext& ctx) { return delete_interest(deps, ctx); }),
		chains::with_chain(RouteDef("POST", "/api/rss/rescore", [deps](RequestContext&) {
			(void)deps.database.with(reset_scores);
			deps.background.score_soon(kArticlesPerRescoring);
			return http::json_reply(Json::object({ { "ok", true }, { "queued", true } }));
		}), kRescore, [&collector](const RequestContext&, const Json&) {
			return chains::Order{ "all", [&collector](const chains::WorkPtr& work) { collector.start_rescore(work); } };
		}, deps.chains),
	};
}

}
