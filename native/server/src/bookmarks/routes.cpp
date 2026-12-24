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
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"
#include "js/coerce.hpp"
#include "settings/privacy.hpp"

namespace memoria::server::bookmarks {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxPageBytes = 4 * 1024 * 1024;		//拡張が送ってくるページの上限
constexpr double kDefaultLimit = 50;
constexpr double kMaxLimit = 200;

using Deps = std::shared_ptr<const RouteDeps>;

Reply queued_reply(const Deps& deps, Json body, int status = 200) {
	body.set("queued", true);
	body.set("queueDepth", deps->summaries.depth());
	return http::json_reply(body, status);
}

bool auto_summarize(const Deps& deps) {
	return deps->database.with([](db::Database& db) { return settings::feature_enabled(settings::load(db), "bookmarks_auto_summarize"); });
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
	//切ってあっても保存はする。あとから「再要約」で作れる
	if (auto_summarize(deps)) deps->summaries.enqueue(saved.id);
	try {
		deps->remember_page(url, saved.title, html);
	} catch (const std::exception& error) {
		ctx.log.warn(std::string("could not read the link card of the saved page: ") + error.what());
	}
	return queued_reply(deps, Json::object({ { "id", saved.id } }));
}

//画面の「+ ブックマーク追加」。URL の先を取りに行く
Reply save_from_url(const Deps& deps, const RequestContext& ctx) {
	const std::string url = js::trimmed(http::read_json(ctx).value_or(Json()).at("url"));
	const std::string lower = portus::to_lower(url);
	if (!portus::starts_with(lower, "http://") && !portus::starts_with(lower, "https://")) return http::error_reply("url (http/https) required", 400);
	const auto duplicate = [](std::int64_t id) { return http::json_reply(Json::object({ { "duplicate", true }, { "id", id } })); };
	if (const auto existing = find_saved(deps->database, url)) return duplicate(*existing);
	try {
		const FetchedPage page = deps->fetch_page(url);
		const std::string title = page.title.empty() ? url : page.title;
		const SavedPage saved = save_page(deps->database, deps->files, url, title, page.html);
		if (saved.duplicate) return duplicate(saved.id);
		deps->summaries.enqueue(saved.id);
		return queued_reply(deps, Json::object({ { "id", saved.id }, { "title", saved.title } }), 201);
	} catch (const std::exception& error) {
		return http::error_reply(std::string("fetch / save failed: ") + error.what(), 502);
	}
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

Reply resummarize(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json bookmark = deps->database.with([&](db::Database& db) { return find(db, id); });
	if (bookmark.is_null()) return http::error_reply("not found", 404);
	if (!deps->files.exists(bookmark.at("html_path").as_string())) return http::error_reply("html file missing", 404);
	deps->database.with([&](db::Database& db) { mark_summary_pending(db, id); });
	deps->summaries.enqueue(static_cast<std::int64_t>(id));
	return queued_reply(deps, Json::object({ { "ok", true } }));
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
		route("POST", "/api/bookmarks/from-url", save_from_url).with_body_limit(kMaxPageBytes),
		route("POST", "/api/bookmarks/{id}/resummarize", resummarize).with_body_limit(kMaxPageBytes),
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
