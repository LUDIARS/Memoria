// Domain: shopping-search
#include "shopping/routes.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>

#include <portus/text.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "runtime/stop.hpp"
#include "shopping/config_check.hpp"
#include "shopping/settings.hpp"

namespace memoria::server::shopping {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

const chains::Operation kRefresh{ .number = 0x1818, .root = "shopping-refresh", .timeout_ms = 250'000, .lane = kLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kSearch{ .number = 0x1819, .root = "shopping-search", .timeout_ms = 250'000, .lane = kLane, .is_same_machine_only = true, .is_read_only = true };

constexpr const char* kBusy = "shopping crawl already running";
constexpr std::size_t kMaxQueryChars = 120;

Reply replace_config(db::SharedDatabase& database, const RequestContext& ctx) {
	const CheckedConfig checked = check_config(http::read_json(ctx).value_or(Json()));
	if (!checked.issues.items().empty()) return http::json_reply(Json::object({ { "error", "invalid shopping config" }, { "issues", checked.issues } }), 400);
	return http::json_reply(database.with([&](db::Database& db) { return save_config(db, checked.config); }));
}

Reply refresh(Collector& collector) {
	const std::optional<Json> digest = collector.refresh();
	return digest ? http::json_reply(Json::object({ { "digest", *digest } })) : http::error_reply(kBusy, 409);
}

//探す語。空か長すぎれば chains::Refusal
std::string read_query(const Json& body) {
	std::string query(portus::ecma_trim(body.at("query").as_string()));
	const auto characters = static_cast<std::size_t>(std::ranges::count_if(query, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
	if (query.empty() || characters > kMaxQueryChars) throw chains::invalid_argument("商品名を1〜120文字で入力してください");
	return query;
}

Reply search(Collector& collector, const RequestContext& ctx) {
	const std::optional<Json> found = collector.search(read_query(http::read_json_object(ctx)));
	if (found) return http::json_reply(*found);
	Reply reply = http::error_reply(kBusy, 429);
	http::set_header(reply, "retry-after", "5");
	return reply;
}

//本体が終わるときに打ち切られたら 503
Reply unless_stopped(const std::function<Reply()>& work) {
	try {
		return work();
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	}
}

}

http::Routes routes(db::SharedDatabase& database, Collector& collector, chains::Ledger& ledger) {
	return {
		portus::RouteDef("GET", "/api/shopping/config", [&database](RequestContext&) { return http::json_reply(database.with(load_config)); }),
		portus::RouteDef("PUT", "/api/shopping/config", [&database](RequestContext& ctx) { return replace_config(database, ctx); }),
		portus::RouteDef("GET", "/api/shopping/deals", [&database](RequestContext&) { return http::json_reply(Json::object({ { "digest", database.with(load_digest) } })); }),
		chains::with_chain(portus::RouteDef("POST", "/api/shopping/deals/refresh", [&collector](RequestContext&) { return unless_stopped([&] { return refresh(collector); }); }), kRefresh,
			[&collector](const RequestContext&, const Json&) {
				return chains::Order{ kDealsTarget, [&collector](const chains::WorkPtr& work) { collector.start_refresh(work); } };
			}, ledger),
		chains::with_chain(portus::RouteDef("POST", "/api/shopping/search", [&collector](RequestContext& ctx) { return unless_stopped([&] { return search(collector, ctx); }); }), kSearch,
			[&collector](const RequestContext&, const Json& params) {
				const std::string query = read_query(params);
				return chains::Order{ search_target(query), [&collector, query](const chains::WorkPtr& work) { collector.start_search(query, work); } };
			}, ledger),
	};
}

}
