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

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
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
constexpr const char* kWordLane = "word-check";

chains::Operation cloud_operation(std::uint16_t number, const char* root) {
	return { .number = number, .root = root, .timeout_ms = 1'250'000, .lane = kCloudLane, .max_running = 4, .is_durable = true };
}

chains::Operation word_operation() {
	return { .number = 0x1013, .root = "word-check", .timeout_ms = 65'000, .lane = kWordLane, .max_running = 2, .is_read_only = true };
}

using Deps = std::shared_ptr<const RouteDeps>;

//作る雲と、その材料。まだ行は無い
struct Plan {
	NewCloud cloud;
	std::string docs;
	std::size_t documents = 0;
};

//材料が無ければ chains::Refusal
Plan plan_from_bookmarks(db::Database& db, const SourceReader& sources, const std::string& category) {
	const std::optional<std::string> chosen = category.empty() ? std::nullopt : std::optional(category);
	const Json bookmarks = sources.bookmarks(db, chosen, kMaxListedBookmarks);
	if (bookmarks.items().empty()) throw chains::conflict("no bookmarks");
	return { .cloud = { .origin = "bookmarks", .label = chosen ? "bookmarks:" + category : "all bookmarks" }, .docs = bookmark_list(bookmarks), .documents = bookmarks.items().size() };
}

Plan plan_from_dig(db::Database& db, const SourceReader& sources, double dig_id) {
	const Json session = sources.dig_session(db, dig_id);
	if (session.is_null()) throw chains::not_found("dig session not found");
	const std::string& status = session.at("status").as_string();
	if (status != "done") throw chains::conflict("dig status: " + status);
	const Json& result = session.at("result");
	std::string docs = dig_sources(result);
	if (docs.empty()) throw chains::conflict("dig has no sources");
	return { .cloud = { .origin = "dig", .label = session.at("query").as_string(), .dig_id = dig_id }, .docs = std::move(docs), .documents = result.at("sources").items().size() };
}

Plan plan_cloud(const Deps& deps, const Json& wanted) {
	const Json& origin = wanted.at("origin");
	if (origin != Json("bookmarks") && origin != Json("dig")) throw chains::invalid_argument("origin must be bookmarks or dig");
	Plan plan = deps->clouds.database.with([&](db::Database& db) {
		if (origin == Json("dig")) return plan_from_dig(db, deps->sources, js::to_number(wanted.at("digId")));
		return plan_from_bookmarks(db, deps->sources, wanted.at("category").as_string());
	});
	const Json& parent = wanted.at("parentCloudId");
	if (parent.is_number()) plan.cloud.parent_id = parent.as_number();
	plan.cloud.parent_word = js::string_only(wanted.at("parentWord"));
	return plan;
}

Plan plan_from_one_bookmark(const Deps& deps, double bookmark_id) {
	const Json bookmark = deps->clouds.database.with([&](db::Database& db) { return deps->sources.bookmark(db, bookmark_id); });
	if (bookmark.is_null()) throw chains::not_found("not found");
	const std::string& title = bookmark.at("title").as_string();
	return {
		.cloud = { .origin = "bookmark", .label = title.empty() ? bookmark.at("url").as_string() : title, .bookmark_id = bookmark_id },
		.docs = single_bookmark(bookmark, deps->page_text(bookmark)), .documents = 1,
	};
}

//行を作って、列に積む
std::int64_t carry_out(const Deps& deps, const Plan& plan, const chains::WorkPtr& work) {
	const std::int64_t id = deps->clouds.database.with([&](db::Database& db) { return insert(db, plan.cloud); });
	work->writes_to(js::to_string(Json(id)));
	start_cloud(deps->clouds, { .id = static_cast<double>(id), .label = plan.cloud.label, .docs = plan.docs, .documents = plan.documents }, work);
	return id;
}

chains::Order order_of(const Deps& deps, Plan plan) {
	return { .target = "", .launch = [deps, plan = std::move(plan)](const chains::WorkPtr& work) { (void)carry_out(deps, plan, work); } };
}

//今の口の答え。断る状態は、無いものだけが 404 で、ほかは 400
template <class F>
Reply queued_reply(const Deps& deps, F&& make_plan) {
	try {
		const std::int64_t id = carry_out(deps, make_plan(), deps->clouds.chains.open(kCloudLane, ""));
		return http::json_reply(Json::object({ { "id", id }, { "queued", true } }));
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status() == 404 ? 404 : 400);
	}
}

Reply start(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json(ctx).value_or(Json());
	if (!js::truthy(body)) return http::error_reply("body required", 400);
	return queued_reply(deps, [&] { return plan_cloud(deps, body); });
}

Reply start_from_bookmark(const Deps& deps, const RequestContext& ctx) {
	return queued_reply(deps, [&] { return plan_from_one_bookmark(deps, http::number_param(ctx, "id")); });
}

Reply show(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->clouds.database.with([&](db::Database& db) {
		Json cloud = find(db, id);
		if (cloud.is_null()) return http::error_reply("not found", 404);
		cloud.set("related_pages", related_pages(db, deps->sources, cloud));
		return http::json_reply(cloud);
	});
}

Reply show_graph(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const double radius = std::clamp(http::number_query_or(ctx, "radius", kMaxRadius), 1.0, kMaxRadius);
	return deps->clouds.database.with([&](db::Database& db) {
		return find(db, id).is_null() ? http::error_reply("not found", 404) : http::json_reply(graph_around(db, id, radius));
	});
}

Reply show_siblings(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->clouds.database.with([&](db::Database& db) {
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

	return deps->clouds.database.with([&](db::Database& db) {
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

struct WordQuestion {
	std::string word;
	std::string context;
};

WordQuestion word_question(const Json& wanted) {
	const Json& word = wanted.at("word");
	const Json& context = wanted.at("context");
	if (!word.is_string() || !context.is_string()) throw chains::invalid_argument("word and context required");
	return { word.as_string(), context.as_string() };
}

Json judge(const Deps& deps, const WordQuestion& question, chains::Step& step) {
	return step.run({ .name = "judge", .failure = "llm-failed" }, [&](chains::Step& unit) {
		const std::optional<Json> verdict = check_relevance(deps->clouds.llm, question.word, question.context, unit.stop());
		if (!verdict) throw chains::Failure("reply-unreadable", true, "parse error");
		unit.result(*verdict);
		return *verdict;
	});
}

Reply validate_word(const Deps& deps, const RequestContext& ctx) {
	try {
		const WordQuestion question = word_question(http::read_json_object(ctx));
		return http::json_reply(deps->clouds.chains.run_here(kWordLane, "", [&](chains::Step& step) { return judge(deps, question, step); }));
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), 400);
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const chains::Failure& unreadable) {
		return http::json_reply(Json::object({ { "related", false }, { "reason", unreadable.what() } }));
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 500);
	}
}

Reply show_of_bookmark(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps->clouds.database.with([&](db::Database& db) {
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
	chains::Ledger& ledger = deps->clouds.chains;
	return {
		chains::with_chain(route("POST", "/api/wordcloud", start), cloud_operation(0x1011, "word-cloud"),
			[deps](const RequestContext&, const Json& params) { return order_of(deps, plan_cloud(deps, params)); }, ledger),
		route("GET", "/api/wordcloud", [](const Deps& own, const RequestContext&) { return http::json_reply(Json::object({ { "items", own->clouds.database.with(list) } })); }),
		route("GET", "/api/wordcloud/{id}", show),
		route("GET", "/api/wordcloud/{id}/graph", show_graph),
		route("GET", "/api/wordcloud/{id}/siblings", show_siblings),
		route("POST", "/api/wordcloud/merge", merge),
		chains::with_chain(route("POST", "/api/wordcloud/validate-word", validate_word), word_operation(), [deps](const RequestContext&, const Json& params) {
			return chains::Order{ "", [deps, question = word_question(params)](const chains::WorkPtr& work) {
				deps->clouds.chains.run_in_background(work, [deps, question](chains::Step& step) { return judge(deps, question, step); });
			} };
		}, ledger),
		chains::with_chain(route("POST", "/api/bookmarks/{id}/wordcloud", start_from_bookmark), cloud_operation(0x1012, "bookmark-word-cloud"),
			[deps](const RequestContext& ctx, const Json&) { return order_of(deps, plan_from_one_bookmark(deps, http::number_param(ctx, "id"))); }, ledger),
		route("GET", "/api/bookmarks/{id}/wordcloud", show_of_bookmark),
	};
}

}
