// Domain: memo-and-diary
#include "bookmarks/routes.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "bookmarks/store.hpp"
#include "bookmarks/summary_jobs.hpp"
#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/fetch_error.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::bookmarks {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxPageBytes = 4 * 1024 * 1024;		//拡張が送ってくるページの上限
constexpr double kDefaultLimit = 50;
constexpr double kMaxLimit = 200;
constexpr std::size_t kMaxShownTitle = 500;
constexpr const char* kSaveLane = "bookmark-save";		//対象は URL

const chains::Operation kSaveFromUrl{ .number = 0x1030, .root = "bookmark-from-url", .timeout_ms = 35'000, .lane = kSaveLane, .max_running = 4, .is_durable = true };
//1 つずつ動かし、待ちは 3 つまで
const chains::Operation kResummarize{ .number = 0x1031, .root = "bookmark-summary", .timeout_ms = 760'000, .lane = kSummaryLane, .max_running = 4, .is_durable = true };

using Deps = std::shared_ptr<const RouteDeps>;

Reply queued_reply(const Deps& deps, Json body, bool is_queued, int status = 200) {
	body.set("queued", is_queued);
	body.set("queueDepth", deps->summaries.depth());
	return http::json_reply(body, status);
}

Reply duplicate_reply(const Deps& deps, std::int64_t id) {
	deps->database.with([&](db::Database& db) { record_access(db, id); });
	return http::json_reply(Json::object({ { "id", id }, { "duplicate", true } }));
}

//ブラウザの拡張が、開いているページの HTML を送ってくる
Reply save_sent_page(const Deps& deps, const RequestContext& ctx) {
	const std::optional<Json> body = http::read_json(ctx);
	if (!body || !body->at("html").is_string() || !body->at("url").is_string()) return http::error_reply("html, url, title required", 400);
	const std::string& url = body->at("url").as_string();
	const std::string& html = body->at("html").as_string();
	const std::string title = js::string_only(body->at("title")).value_or(url);
	if (const auto existing = find_saved(deps->database, url)) return duplicate_reply(deps, *existing);

	const SavedPage saved = save_page(deps->database, deps->files, url, title, html);
	if (saved.duplicate) return duplicate_reply(deps, saved.id);
	const bool is_queued = summarize_if_automatic(deps->database, deps->summaries, saved.id);
	try {
		deps->remember_page(url, saved.title, html);
	} catch (const std::exception& error) {
		ctx.log.warn(std::string("could not read the link card of the saved page: ") + error.what());
	}
	return queued_reply(deps, Json::object({ { "id", saved.id } }), is_queued);
}

//画面の「+ ブックマーク追加」の url。断るときは chains::Refusal
std::string wanted_url(const Json& body) {
	std::string url = js::trimmed(body.at("url"));
	const std::string lower = portus::to_lower(url);
	if (!portus::starts_with(lower, "http://") && !portus::starts_with(lower, "https://")) throw chains::invalid_argument("url (http/https) required");
	return url;
}

const chains::Part kPage{ .name = "page", .failure = "page-unavailable" };
const chains::Part kSaved{ .name = "saved", .failure = "storage-failed", .after = "page", .effect = portus::UnitEffect::committed };

//URL の先を取りに行って保存する。もうあれば、単位を足さずにその番号を返す
SavedPage fetch_and_save(const Deps& deps, const std::string& url, chains::Step& step) {
	if (const auto existing = find_saved(deps->database, url)) {
		return { *existing, deps->database.with([&](db::Database& db) { return find(db, static_cast<double>(*existing)); }).at("title").as_string(), true };
	}
	step.plan(kPage);
	step.plan(kSaved);
	const FetchedPage page = step.run(kPage, [&](chains::Step& unit) {
		try {
			FetchedPage out = deps->fetch_page(url, unit.stop());
			unit.result(Json::object({ { "title", js::slice_units(out.title, kMaxShownTitle) }, { "bytes", out.html.size() } }));
			return out;
		} catch (const net::UnsupportedContent& error) {
			throw chains::Failure("unsupported-content", false, error.what());
		}
	});
	return step.run(kSaved, [&](chains::Step& unit) {
		SavedPage saved = save_page(deps->database, deps->files, url, page.title.empty() ? url : page.title, page.html);
		unit.result(Json::object({ { "id", saved.id }, { "duplicate", saved.duplicate } }));
		return saved;
	});
}

Json saved_view(const SavedPage& saved) {
	return Json::object({ { "id", saved.id }, { "title", saved.title }, { "duplicate", saved.duplicate } });
}

Reply save_from_url(const Deps& deps, const RequestContext& ctx) {
	try {
		const std::string url = wanted_url(http::read_json(ctx).value_or(Json()));
		SavedPage saved;
		(void)deps->chains.run_here(kSaveLane, url, [&](chains::Step& step) {
			saved = fetch_and_save(deps, url, step);
			return saved_view(saved);
		});
		if (saved.duplicate) return http::json_reply(Json::object({ { "duplicate", true }, { "id", saved.id } }));
		const bool is_queued = summarize_if_automatic(deps->database, deps->summaries, saved.id);
		return queued_reply(deps, Json::object({ { "id", saved.id }, { "title", saved.title } }), is_queued, 201);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception& error) {
		return http::error_reply(std::string("fetch / save failed: ") + error.what(), 502);
	}
}

chains::Order saving_from_url(const Deps& deps, const Json& params) {
	const std::string url = wanted_url(params);
	return { url, [deps, url](const chains::WorkPtr& work) {
		deps->chains.run_in_background(work, [deps, url](chains::Step& step) {
			const SavedPage saved = fetch_and_save(deps, url, step);
			if (!saved.duplicate) (void)summarize_if_automatic(deps->database, deps->summaries, saved.id);
			return saved_view(saved);
		});
	} };
}

//Number(c.req.query(name)) || fallback
double query_or(const RequestContext& ctx, const char* name, double fallback) {
	const double value = http::number_query(ctx, name, fallback);
	return std::isnan(value) || value == 0 ? fallback : value;
}

Reply list_page(const Deps& deps, const RequestContext& ctx) {
	Filter filter;
	filter.category = http::text_query(ctx, "category");
	const std::string search(portus::ecma_trim(http::text_query(ctx, "q").value_or("")));
	if (!search.empty()) filter.search = search;
	const std::string sort = http::text_query(ctx, "sort").value_or("");
	const Page page = { std::clamp(query_or(ctx, "limit", kDefaultLimit), 1.0, kMaxLimit), std::max(0.0, query_or(ctx, "offset", 0)) };
	return deps->database.with([&](db::Database& db) {
		Json items = list(db, filter, sort, page);
		return http::json_reply(Json::object({
			{ "items", std::move(items) }, { "total", count(db, filter) }, { "limit", page.limit }, { "offset", page.offset },
		}));
	});
}

Reply show(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->database.with([&](db::Database& db) {
		Json bookmark = find(db, id);
		if (bookmark.is_null()) return http::error_reply("not found", 404);
		bookmark.set("wordcloud", deps->latest_word_cloud(db, id));
		return http::json_reply(bookmark);
	});
}

Reply edit(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json body = http::read_json_object(ctx);
	std::optional<std::vector<std::string>> categories;
	if (const Json& names = body.at("categories"); names.is_array()) {
		categories.emplace();
		std::ranges::transform(names.items(), std::back_inserter(*categories), js::to_string);
	}
	return deps->database.with([&](db::Database& db) {
		if (find(db, id).is_null()) return http::error_reply("not found", 404);
		update(db, id, js::string_only(body.at("memo")), categories);
		return http::json_reply(find(db, id));
	});
}

Reply erase(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const std::optional<std::string> file = deps->database.with([&](db::Database& db) { return remove(db, id); });
	if (file) deps->files.remove(*file);
	return http::json_reply(Json::object({ { "ok", true } }));
}

//要約を作り直せるブックマークの番号。断るときは chains::Refusal
double summarizable(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json bookmark = deps->database.with([&](db::Database& db) { return find(db, id); });
	if (bookmark.is_null()) throw chains::not_found("not found");
	if (!deps->files.exists(bookmark.at("html_path").as_string())) throw chains::not_found("html file missing");
	return id;
}

Reply resummarize(const Deps& deps, const RequestContext& ctx) {
	try {
		const double id = summarizable(deps, ctx);
		deps->database.with([&](db::Database& db) { mark_summary_pending(db, id); });
		deps->summaries.enqueue(static_cast<std::int64_t>(id));
		return queued_reply(deps, Json::object({ { "ok", true } }), true);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
}

chains::Order summary_order(const Deps& deps, const RequestContext& ctx) {
	const double id = summarizable(deps, ctx);
	return { js::to_string(Json(id)), [deps, id](const chains::WorkPtr& work) {
		deps->database.with([&](db::Database& db) { mark_summary_pending(db, id); });
		deps->enqueue_summary(id, work);
	} };
}

//保存したページは他人の書いた HTML なので、直接開いてもスクリプト・通信・送信が動かないようにする (server/lib/stored-html.ts)
constexpr const char* kStoredHtmlPolicy =
	"sandbox; default-src 'none'; script-src 'none'; connect-src 'none'; style-src 'unsafe-inline'; img-src data:; "
	"form-action 'none'; base-uri 'none'; frame-ancestors 'none'";

Reply show_html(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json bookmark = deps->database.with([&](db::Database& db) { return find(db, id); });
	if (bookmark.is_null()) return http::text_reply("not found", 404);
	std::optional<std::string> html = deps->files.read(bookmark.at("html_path").as_string());
	if (!html) return http::text_reply("html missing", 404);
	return Reply(200, std::move(*html), {
		{ "content-type", "text/html; charset=utf-8" }, { "content-security-policy", kStoredHtmlPolicy }, { "x-content-type-options", "nosniff" },
		{ "referrer-policy", "no-referrer" }, { "cache-control", "no-store" },
	});
}

Reply show_accesses(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->database.with([&](db::Database& db) { return http::json_reply(Json::object({ { "items", list_accesses(db, id) } })); });
}

}

http::Routes routes(RouteDeps route_deps) {
	const EnvLookup env = route_deps.env;
	const Deps deps = std::make_shared<const RouteDeps>(std::move(route_deps));
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const Deps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	//ページを受け取る・取りに行かせる・LLM を動かす口は、この PC の画面か、鍵を持つ拡張だけに開ける
	http::Routes guarded = {
		route("POST", "/api/bookmark", save_sent_page).with_body_limit(kMaxPageBytes),
		chains::with_chain(route("POST", "/api/bookmarks/from-url", save_from_url).with_body_limit(kMaxPageBytes), kSaveFromUrl,
			[deps](const RequestContext&, const Json& params) { return saving_from_url(deps, params); }, deps->chains),
		chains::with_chain(route("POST", "/api/bookmarks/{id}/resummarize", resummarize).with_body_limit(kMaxPageBytes), kResummarize,
			[deps](const RequestContext& ctx, const Json&) { return summary_order(deps, ctx); }, deps->chains),
	};
	http::Routes table = http::require_scope(http::Scope::bookmark, env, std::move(guarded));
	http::append(table, {
		route("GET", "/api/bookmarks", list_page),
		route("GET", "/api/bookmarks/{id}", show),
		route("PATCH", "/api/bookmarks/{id}", edit),
		route("DELETE", "/api/bookmarks/{id}", erase),
		route("GET", "/api/bookmarks/{id}/html", show_html),
		route("GET", "/api/bookmarks/{id}/accesses", show_accesses),
	});
	return table;
}

}
