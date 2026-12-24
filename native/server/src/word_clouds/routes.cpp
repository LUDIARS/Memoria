// Domain: word-clouds
#include "word_clouds/routes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "runtime/stop.hpp"
#include "word_clouds/documents.hpp"
#include "word_clouds/extract.hpp"
#include "word_clouds/graph.hpp"
#include "word_clouds/merge.hpp"
#include "word_clouds/store.hpp"

namespace memoria::server::word_clouds {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kMaxListedBookmarks = 80;
constexpr double kMaxRadius = 3;
constexpr std::size_t kMaxLabelUnits = 200;
constexpr std::size_t kMaxJoinedLabelUnits = 160;

using Deps = std::shared_ptr<const RouteDeps>;

Reply queued_reply(std::int64_t id) {
	return http::json_reply(Json::object({ { "id", id }, { "queued", true } }));
}

//材料と、その名前。作れないなら断る応答
struct Material {
	std::string label;
	std::string docs;
	std::optional<double> dig_id;
	std::optional<Reply> refusal;
};

Material refused(std::string_view message, int status) {
	return { .label = {}, .docs = {}, .dig_id = {}, .refusal = http::error_reply(message, status) };
}

Material bookmark_material(db::Database& db, const SourceReader& sources, const std::string& category) {
	const std::optional<std::string> chosen = category.empty() ? std::nullopt : std::optional(category);
	const Json bookmarks = sources.bookmarks(db, chosen, kMaxListedBookmarks);
	if (bookmarks.items().empty()) return refused("no bookmarks", 400);
	return { .label = chosen ? "bookmarks:" + category : "all bookmarks", .docs = bookmark_list(bookmarks), .dig_id = {}, .refusal = {} };
}

Material dig_material(db::Database& db, const SourceReader& sources, double dig_id) {
	const Json session = sources.dig_session(db, dig_id);
	if (session.is_null()) return refused("dig session not found", 404);
	const std::string& status = session.at("status").as_string();
	if (status != "done") return refused("dig status: " + status, 400);
	std::string docs = dig_sources(session.at("result"));
	if (docs.empty()) return refused("dig has no sources", 400);
	return { .label = session.at("query").as_string(), .docs = std::move(docs), .dig_id = dig_id, .refusal = {} };
}

Reply start(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json(ctx).value_or(Json());
	if (!js::truthy(body)) return http::error_reply("body required", 400);
	const Json& origin = body.at("origin");
	if (origin != Json("bookmarks") && origin != Json("dig")) return http::error_reply("origin must be bookmarks or dig", 400);

	Material material = deps->database.with([&](db::Database& db) {
		if (origin == Json("dig")) return dig_material(db, deps->sources, js::to_number(body.at("digId")));
		return bookmark_material(db, deps->sources, body.at("category").as_string());
	});
	if (material.refusal) return std::move(*material.refusal);

	const Json& parent = body.at("parentCloudId");
	const std::int64_t id = deps->database.with([&](db::Database& db) {
		return insert(db, {
			.origin = origin.as_string(), .label = material.label, .dig_id = material.dig_id, .bookmark_id = {},
			.parent_id = parent.is_number() ? std::optional(parent.as_number()) : std::nullopt, .parent_word = js::string_only(body.at("parentWord")),
		});
	});
	deps->enqueue(static_cast<double>(id), material.docs, material.label);
	return queued_reply(id);
}

Reply start_from_bookmark(const Deps& deps, const RequestContext& ctx) {
	const double bookmark_id = http::number_param(ctx, "id");
	const Json bookmark = deps->database.with([&](db::Database& db) { return deps->sources.bookmark(db, bookmark_id); });
	if (bookmark.is_null()) return http::error_reply("not found", 404);
	const std::string docs = single_bookmark(bookmark, deps->page_text(bookmark));
	const std::string& title = bookmark.at("title").as_string();
	const std::string& label = title.empty() ? bookmark.at("url").as_string() : title;
	const std::int64_t id = deps->database.with([&](db::Database& db) {
		return insert(db, { .origin = "bookmark", .label = label, .dig_id = {}, .bookmark_id = bookmark_id, .parent_id = {}, .parent_word = {} });
	});
	deps->enqueue(static_cast<double>(id), docs, label);
	return queued_reply(id);
}

Reply show(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->database.with([&](db::Database& db) {
		Json cloud = find(db, id);
		if (cloud.is_null()) return http::error_reply("not found", 404);
		cloud.set("related_pages", related_pages(db, deps->sources, cloud));
		return http::json_reply(cloud);
	});
}

Reply show_graph(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const double radius = std::clamp(http::number_query_or(ctx, "radius", kMaxRadius), 1.0, kMaxRadius);
	return deps->database.with([&](db::Database& db) {
		return find(db, id).is_null() ? http::error_reply("not found", 404) : http::json_reply(graph_around(db, id, radius));
	});
}

Reply show_siblings(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->database.with([&](db::Database& db) {
		const Json cloud = find(db, id);
		if (cloud.is_null()) return http::error_reply("not found", 404);
		const Json& parent = cloud.at("parent_cloud_id");
		return http::json_reply(Json::object({ { "items", js::truthy(parent) ? list_siblings(db, id, parent) : Json::array() } }));
	});
}

Reply merge(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	std::vector<double> ids;
	std::string id_list;
	for (const Json& item : body.at("cloudIds").items()) {
		const double id = js::to_number(item);
		if (!std::isfinite(id)) continue;
		ids.push_back(id);
		id_list += (id_list.empty() ? "" : ",") + js::to_string(Json(id));
	}
	if (ids.size() < 2) return http::error_reply("cloudIds[] (>=2) required", 400);

	return deps->database.with([&](db::Database& db) {
		std::vector<Json> done;
		std::string labels;
		for (const double id : ids) {
			Json cloud = find(db, id);
			if (cloud.at("status") != Json("done") || !js::truthy(cloud.at("result"))) continue;
			labels += (done.empty() ? "" : " + ") + cloud.at("label").as_string();
			done.push_back(std::move(cloud));
		}
		if (done.size() < 2) return http::error_reply("need at least 2 completed clouds", 400);
		std::string label = js::slice_units(portus::ecma_trim(body.at("label").as_string()), kMaxLabelUnits);
		if (label.empty()) label = "merged: " + js::slice_units(labels, kMaxJoinedLabelUnits);
		const Json& parent = done.front().at("parent_cloud_id");
		const std::int64_t id = insert(db, {
			.origin = "merged", .label = std::move(label), .dig_id = {}, .bookmark_id = {},
			.parent_id = parent.is_number() ? std::optional(parent.as_number()) : std::nullopt, .parent_word = id_list,
		});
		save_result(db, static_cast<double>(id), merged_result(done));
		return http::json_reply(Json::object({ { "id", id } }));
	});
}

Reply validate_word(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const Json& word = body.at("word");
	const Json& context = body.at("context");
	if (!word.is_string() || !context.is_string()) return http::error_reply("word and context required", 400);
	try {
		return http::json_reply(check_relevance(deps->llm, word.as_string(), context.as_string()));
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 500);
	}
}

Reply show_of_bookmark(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->database.with([&](db::Database& db) {
		if (deps->sources.bookmark(db, id).is_null()) return http::error_reply("not found", 404);
		return http::json_reply(Json::object({ { "cloud", latest_of_bookmark(db, id) } }));
	});
}

}

http::Routes routes(RouteDeps route_deps) {
	const Deps deps = std::make_shared<const RouteDeps>(std::move(route_deps));
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const Deps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("POST", "/api/wordcloud", start),
		route("GET", "/api/wordcloud", [](const Deps& own, const RequestContext&) { return http::json_reply(Json::object({ { "items", own->database.with(list) } })); }),
		route("GET", "/api/wordcloud/{id}", show),
		route("GET", "/api/wordcloud/{id}/graph", show_graph),
		route("GET", "/api/wordcloud/{id}/siblings", show_siblings),
		route("POST", "/api/wordcloud/merge", merge),
		route("POST", "/api/wordcloud/validate-word", validate_word),
		route("POST", "/api/bookmarks/{id}/wordcloud", start_from_bookmark),
		route("GET", "/api/bookmarks/{id}/wordcloud", show_of_bookmark),
	};
}

}
