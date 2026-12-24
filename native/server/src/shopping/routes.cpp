// Domain: shopping-search
#include "shopping/routes.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>

#include <portus/text.hpp>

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

Reply search(Collector& collector, const RequestContext& ctx) {
	const std::string query(portus::ecma_trim(http::read_json_object(ctx).at("query").as_string()));
	const auto characters = static_cast<std::size_t>(std::ranges::count_if(query, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
	if (query.empty() || characters > kMaxQueryChars) return http::error_reply("商品名を1〜120文字で入力してください", 400);
	const std::optional<Json> found = collector.search(query);
	if (found) return http::json_reply(*found);
	Reply reply = http::error_reply(kBusy, 429);
	http::set_header(reply, "retry-after", "5");
	return reply;
}

//本体が終わるときに打ち切られたら 503
Reply unless_stopped(const std::function<Reply()>& work) {
	try {
		return work();
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	}
}

}

http::Routes routes(db::SharedDatabase& database, Collector& collector) {
	return {
		portus::RouteDef("GET", "/api/shopping/config", [&database](RequestContext&) { return http::json_reply(database.with(load_config)); }),
		portus::RouteDef("PUT", "/api/shopping/config", [&database](RequestContext& ctx) { return replace_config(database, ctx); }),
		portus::RouteDef("GET", "/api/shopping/deals", [&database](RequestContext&) { return http::json_reply(Json::object({ { "digest", database.with(load_digest) } })); }),
		portus::RouteDef("POST", "/api/shopping/deals/refresh", [&collector](RequestContext&) { return unless_stopped([&] { return refresh(collector); }); }),
		portus::RouteDef("POST", "/api/shopping/search", [&collector](RequestContext& ctx) { return unless_stopped([&] { return search(collector, ctx); }); }),
	};
}

}
