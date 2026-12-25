// Domain: task-management
#include "tasks/routes.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/retry_key.hpp"
#include "js/coerce.hpp"
#include "repo_watch/store.hpp"

namespace memoria::server::tasks {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::chrono::seconds kMaxWait{ 9 };		//1 つの要求で Actio を待つ、全部の往復の合計。相手は 10 秒より長く待つ
constexpr std::size_t kKeptRequests = 1000;
constexpr double kDefaultLimit = 100;
constexpr double kMaxLimit = 200;
constexpr std::array<std::string_view, 3> kStatuses = { "todo", "doing", "done" };
constexpr std::array<std::string_view, 3> kListedKinds = { "task", "goal", "all" };

template <std::size_t N>
std::optional<std::string> one_of(const std::array<std::string_view, N>& allowed, const std::optional<std::string>& value) {
	return value && std::ranges::find(allowed, *value) != allowed.end() ? value : std::nullopt;
}

Json trimmed_text(const Json& value) {
	return Json(portus::ecma_trim(value.as_string()));
}

Reply upstream_failure(const RequestContext& ctx, const ActioFailure& failure) {
	ctx.log.error(std::string("Actio failed: ") + failure.what());
	return http::error_reply(failure.reason(), 502);
}

Json listed(const JournalDeps& deps, const RequestContext& ctx) {
	const std::vector<Json> items = deps.tasks.list({
		.status = one_of(kStatuses, http::text_query(ctx, "status")),
		.kind = one_of(kListedKinds, http::text_query(ctx, "kind")).value_or("task"),
		.limit = http::js_min(http::number_query(ctx, "limit", kDefaultLimit), kMaxLimit),
		.offset = http::js_max(0, http::number_query(ctx, "offset", 0)),
	});
	return Json::object({ { "items", Json(items) } });
}

Reply list(const JournalDeps& deps, const RequestContext& ctx) {
	Reply reply;
	try {
		reply = http::json_reply(listed(deps, ctx));
	} catch (const http::BadQuery&) {
		throw;
	} catch (const ActioFailure& failure) {
		reply = upstream_failure(ctx, failure);
	} catch (const std::exception& error) {
		//下の見出しを、失敗の応答にも付けるために、ここで受ける
		ctx.log.error(std::string("handler failed: ") + error.what());
		reply = http::internal_error_reply();
	}
	http::set_header(reply, "x-memoria-task-backend", deps.tasks.backend_name());
	return reply;
}

Reply categories(const JournalDeps& deps, const RequestContext&) {
	Json items = deps.tasks.categories();
	const Json watched = deps.database.with(repo_watch::list);
	Json repos = Json::array();
	for (const Json& repo : watched.items()) repos.push_back(repo.at("owner").as_string() + "/" + repo.at("name").as_string());
	return http::json_reply(Json::object({ { "items", std::move(items) }, { "suggestions", Json::object({ { "repos", std::move(repos) } }) } }));
}

Reply add_category(const JournalDeps& deps, const RequestContext& ctx) {
	const std::string name = js::trimmed(http::read_json_object(ctx).at("name"));
	if (name.empty()) return http::error_reply("name required", 400);
	deps.tasks.add_category(name);
	return http::json_reply(Json::object({ { "items", deps.tasks.categories() } }), 201);
}

Reply remove_category(const JournalDeps& deps, const RequestContext& ctx) {
	deps.tasks.remove_category(http::text_param(ctx, "name"));
	return http::json_reply(Json::object({ { "items", deps.tasks.categories() } }));
}

//同じ鍵の 2 度目は、Actio が前に作ったものを返す。日記と記録には、もう残してあれば足さない
Json create_once(const JournalDeps& deps, http::SeenRequests& seen, const std::string& key, Json input) {
	input.set("source_ref", key);
	if (!seen.add(key)) return deps.tasks.insert(input);
	try {
		return create_task(deps, input, portus::now_ms());
	} catch (...) {
		seen.forget(key);
		throw;
	}
}

Reply create(const JournalDeps& deps, http::SeenRequests& seen, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string title = js::trimmed(body.at("title"));
	if (title.empty()) return http::error_reply("title required", 400);
	const Json& key = body.at("request_key");
	if (!key.is_null() && !http::is_retry_key(key)) return http::error_reply("request_key must be 1-128 characters of letters, digits, '.', '_', ':' or '-'", 400);
	const Json input = Json::object({
		{ "title", title },
		{ "details", js::trimmed(body.at("details")) },
		{ "status", one_of(kStatuses, js::string_only(body.at("status"))).value_or("todo") },
		{ "kind", body.at("kind").as_string() == "goal" ? "goal" : "task" },
		{ "creator_type", body.at("creator_type").as_string() == "ai" ? "ai" : "human" },
		{ "due_at", body.at("due_at").is_string() ? body.at("due_at") : Json() },
		{ "share_actio", js::truthy(body.at("share_actio")) },
		{ "category", body.at("category").is_string() ? trimmed_text(body.at("category")) : Json() },
	});
	return http::json_reply(Json::object({ { "task", key.is_null() ? create_task(deps, input, portus::now_ms()) : create_once(deps, seen, key.as_string(), input) } }), 201);
}

//受け付ける項目だけを、決まった順に
Json patch_of(const Json& body) {
	Json patch = Json::object();
	if (body.at("title").is_string()) patch.set("title", trimmed_text(body.at("title")));
	if (body.at("details").is_string()) patch.set("details", trimmed_text(body.at("details")));
	if (const auto status = one_of(kStatuses, js::string_only(body.at("status")))) patch.set("status", *status);
	const std::string& kind = body.at("kind").as_string();
	if (kind == "task" || kind == "goal") patch.set("kind", kind);
	const Json* due_at = body.find("due_at");
	if (due_at && (due_at->is_null() || due_at->is_string())) patch.set("due_at", js::truthy(*due_at) ? *due_at : Json());
	if (body.at("share_actio").is_bool()) patch.set("share_actio", body.at("share_actio"));
	const Json* category = body.find("category");
	if (category && (category->is_null() || category->is_string())) patch.set("category", *category);
	return patch;
}

Reply change(const JournalDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (deps.tasks.find(id).is_null()) return http::error_reply("not found", 404);
	Json changed = change_task(deps, id, patch_of(http::read_json_object(ctx)), portus::now_ms());
	if (changed.is_null()) return http::error_reply("task disappeared", 500);
	return http::json_reply(Json::object({ { "task", std::move(changed) } }));
}

Reply remove(const JournalDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (deps.tasks.find(id).is_null()) return http::error_reply("not found", 404);
	deps.tasks.remove(id);
	return http::json_reply(Json::object({ { "ok", true } }));
}

//もう Actio にあるので、2 つ目を作らない
Reply share(const JournalDeps& deps, const RequestContext& ctx) {
	Json task = deps.tasks.find(http::number_param(ctx, "id"));
	if (task.is_null()) return http::error_reply("not found", 404);
	return http::json_reply(Json::object({ { "ok", true }, { "already_in_actio", true }, { "task", std::move(task) } }));
}

}

http::Routes routes(JournalDeps deps) {
	const auto route = [&deps](const char* method, const char* path, auto handler) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) {
			const ActioTasks hurried = deps.tasks.until(std::chrono::steady_clock::now() + kMaxWait);
			try {
				return handler(JournalDeps{ deps.database, hurried, deps.note_in_diary, deps.record }, ctx);
			} catch (const ActioFailure& failure) {
				return upstream_failure(ctx, failure);
			}
		});
	};
	const auto create_new = [seen = std::make_shared<http::SeenRequests>(kKeptRequests)](const JournalDeps& journal, const RequestContext& ctx) { return create(journal, *seen, ctx); };
	return {
		route("GET", "/api/tasks", list),
		route("GET", "/api/tasks/categories", categories),
		route("POST", "/api/tasks/categories", add_category),
		route("DELETE", "/api/tasks/categories/{name}", remove_category),
		route("POST", "/api/tasks", create_new),
		route("PATCH", "/api/tasks/{id}", change),
		route("DELETE", "/api/tasks/{id}", remove),
		route("POST", "/api/tasks/{id}/share/actio", share),
	};
}

}
