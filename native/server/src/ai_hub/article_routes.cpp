// Domain: ai-hub
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <optional>
#include <string_view>
#include <utility>

#include <lapilli/url.hpp>
#include <portus/text.hpp>

#include "ai_hub/articles.hpp"
#include "ai_hub/markdown_export.hpp"
#include "ai_hub/reply_text.hpp"
#include "ai_hub/retag.hpp"
#include "ai_hub/routes.hpp"
#include "ai_hub/tags.hpp"
#include "ai_hub/transcribe.hpp"
#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/same_machine.hpp"
#include "js/coerce.hpp"
#include "net/web_url.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::ai_hub {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxImportBytes = 16 * 1024 * 1024;
constexpr double kRepairedAtOnce = 500;

const chains::Operation kRetag{ .number = 0x1020, .root = "article-retag", .timeout_ms = 1'850'000, .lane = kRetagLane, .is_same_machine_only = true, .is_durable = true };
//同じ記事は 1 つ。違う記事は、Tabula が答えられる分だけ並ぶ
const chains::Operation kTranscribe{ .number = 0x1021, .root = "article-transcribe", .timeout_ms = 26'000, .lane = kTranscribeLane, .max_running = 4, .is_same_machine_only = true, .is_durable = true };

//?tag=言語:TypeScript&tag=プロジェクト:Memoria
Json tags_in_query(const RequestContext& ctx) {
	Json tags = Json::array();
	std::string_view rest = ctx.raw_query;
	while (!rest.empty()) {
		const std::size_t end = std::min(rest.find('&'), rest.size());
		const std::string written = portus::first_query_value("/?" + std::string(rest.substr(0, end)), "tag").value_or("");
		rest.remove_prefix(std::min(end + 1, rest.size()));
		const std::size_t colon = written.find(':');
		if (colon == std::string::npos) continue;
		const std::string_view category = portus::ecma_trim(std::string_view(written).substr(0, colon));
		const std::string_view value = portus::ecma_trim(std::string_view(written).substr(colon + 1));
		if (!category.empty() && !value.empty()) tags.push_back(make_tag(std::string(category), std::string(value)));
	}
	return tags;
}

Reply list(db::SharedDatabase& database, const RequestContext& ctx) {
	const ArticleFilter filter{ .limit = http::number_query(ctx, "limit", 50), .from = http::date_query(ctx, "from"), .to = http::date_query(ctx, "to"), .tags = tags_in_query(ctx) };
	return http::json_reply(Json::object({ { "articles", database.with([&](db::Database& db) { return list_articles(db, filter); }) } }));
}

//パスの番号の記事。無ければ chains::Refusal
Json article_in_path(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) throw chains::invalid_argument("invalid id");
	Json article = database.with([id](db::Database& db) { return find_article(db, id); });
	if (article.is_null()) throw chains::not_found("not found");
	return article;
}

//パスの番号の記事を work に渡す
template <class Work>
Reply with_article(db::SharedDatabase& database, const RequestContext& ctx, Work work) {
	try {
		return work(article_in_path(database, ctx));
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
}

Reply download(const Json& article) {
	const MarkdownFile file = markdown_file(article);
	Reply reply(200, file.text, { { "content-type", "text/markdown; charset=utf-8" } });
	//日本語の名前を読めない相手のために、英数字だけの名前も付ける
	http::set_header(reply, "content-disposition", "attachment; filename=\"ai-article-" + article.at("id").dump() + ".md\"; filename*=UTF-8''" + lapilli::url::encode_uri_component(file.name));
	return reply;
}

Reply repair_bodies(db::SharedDatabase& database) {
	return database.with([](db::Database& db) {
		const Json articles = list_articles(db, { .limit = kRepairedAtOnce, .from = std::nullopt, .to = std::nullopt });
		int repaired = 0;
		for (const Json& article : articles.items()) {
			const std::optional<ArticleText> fixed = repair_article(article.at("body_md").as_string(), article.at("title").as_string());
			if (!fixed) continue;
			set_text(db, article.at("id").as_number(), fixed->title, fixed->body);
			++repaired;
		}
		return http::json_reply(Json::object({ { "repaired", repaired }, { "considered", articles.items().size() } }));
	});
}

//小文字の UUID (版 4)
bool is_publication_key(std::string_view key) {
	constexpr std::string_view kShape = "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx";
	return std::ranges::equal(key, kShape, [](char one, char shape) {
		if (shape == 'x') return (one >= '0' && one <= '9') || (one >= 'a' && one <= 'f');
		if (shape == 'y') return one == '8' || one == '9' || one == 'a' || one == 'b';
		return one == shape;
	});
}

bool is_valid_import(const Json& article) {
	for (const char* const key : { "title", "body_md", "source_url" }) {
		if (portus::ecma_trim(article.at(key).as_string()).empty()) return false;
	}
	const std::optional<net::WebUrl> source = net::parse_web_url(article.at("source_url").as_string());
	return source && net::is_http(*source);
}

//Concordia が公開したナレッジの記事を受け取る。同じ鍵の記事は 1 度だけ入れる
Reply import_knowledge(db::SharedDatabase& database, const RequestContext& ctx) {
	if (!http::is_direct_loopback(http::request_origin(ctx))) return http::error_reply("local_only", 403);
	const std::string key = http::text_param(ctx, "key");
	if (!is_publication_key(key)) return http::error_reply("invalid_publication_key", 400);
	const Json input = http::read_json_object(ctx);
	if (!is_valid_import(input)) return http::error_reply("invalid_article", 400);
	const std::string topic = "concordia:knowledge:" + key;
	return database.with([&](db::Database& db) {
		lapilli::sqlite::Transaction transaction(db);
		if (const std::optional<std::int64_t> id = find_by_topic(db, topic)) return http::json_reply(Json::object({ { "id", *id } }));
		const std::int64_t id = add_article(db, {
			.title = input.at("title").as_string(), .body = input.at("body_md").as_string(), .topic_key = topic,
			.source_refs = Json::array({ Json::object({ { "kind", "knowledge_article" }, { "ref", input.at("source_url") } }) }),
			.origin = "requested", .for_date = std::nullopt, .tags = Json::array({ make_tag("内容タイプ", "ナレッジ") }),
		});
		transaction.commit();
		return http::json_reply(Json::object({ { "id", id } }), 201);
	});
}

Reply transcribe_and_wait(const TranscribeDeps& deps, const Json& article) {
	try {
		return http::json_reply(transcribe(deps, article), 201);
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 502);
	}
}

chains::Order transcription(const TranscribeDeps& deps, const RequestContext& ctx) {
	Json article = article_in_path(deps.database, ctx);
	std::string target = js::to_string(article.at("id"));
	return { std::move(target), [deps, article = std::move(article)](const chains::WorkPtr& work) { start_transcribe(deps, article, work); } };
}

}

http::Routes article_routes(const RouteDeps& deps) {
	db::SharedDatabase& database = deps.digest.database;
	const DigestDeps digest = deps.digest;
	const TranscribeDeps tabula{ database, digest.chains, deps.send_to_tabula };
	http::Routes routes = {
		{ "PUT", "/api/ai/articles/imports/{key}", [&database](RequestContext& ctx) { return import_knowledge(database, ctx); } },
		{ "GET", "/api/ai/articles", [&database](RequestContext& ctx) { return list(database, ctx); } },
		{ "GET", "/api/ai/tags", [&database](RequestContext&) {
			return database.with([](db::Database& db) { return http::json_reply(Json::object({ { "tags", count_tags(db) }, { "total", count_articles(db) } })); });
		} },
		{ "POST", "/api/ai/articles/repair-bodies", [&database](RequestContext&) { return repair_bodies(database); } },
		chains::with_chain({ "POST", "/api/ai/articles/retag", [digest](RequestContext& ctx) { return http::json_reply(retag(digest, http::read_json_object(ctx).at("id"))); } }, kRetag,
			[digest](const RequestContext&, const Json& params) {
				return chains::Order{ "", [digest, id = params.at("id")](const chains::WorkPtr& work) { start_retag(digest, id, work); } };
			}, digest.chains),
		{ "GET", "/api/ai/articles/{id}", [&database](RequestContext& ctx) {
			return with_article(database, ctx, [](const Json& article) { return http::json_reply(Json::object({ { "article", article } })); });
		} },
		{ "GET", "/api/ai/articles/{id}/export.md", [&database](RequestContext& ctx) { return with_article(database, ctx, download); } },
	};
	routes.front().with_body_limit(kMaxImportBytes);
	http::append(routes, deps.guard_tabula({
		chains::with_chain({ "POST", "/api/ai/articles/{id}/transcribe", [tabula](RequestContext& ctx) {
			return with_article(tabula.database, ctx, [&](const Json& article) { return transcribe_and_wait(tabula, article); });
		} }, kTranscribe, [tabula](const RequestContext& ctx, const Json&) { return transcription(tabula, ctx); }, digest.chains),
	}));
	return routes;
}

}
