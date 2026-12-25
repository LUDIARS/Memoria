// Domain: tabula-integration
#include "tabula/local_access.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/same_machine.hpp"
#include "http/scoped_access.hpp"
#include "net/web_url.hpp"
#include "tabula/connection.hpp"

namespace memoria::server::tabula {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

bool is_same_page(const RequestContext& ctx) {
	const std::string site = ctx.headers.combined("sec-fetch-site").value_or("");
	return http::is_same_machine(ctx) && (site.empty() || site == "same-origin" || site == "none");
}

//要求の Host の画面の頭。中継の前が https なら、そちらに合わせる
std::optional<net::WebUrl> page_origin(const RequestContext& ctx) {
	std::optional<net::WebUrl> origin = net::parse_web_url("http://" + ctx.headers.get("host") + "/");
	if (!origin) return std::nullopt;
	const std::string written = ctx.headers.combined("x-forwarded-proto").value_or("");
	const std::string proto = portus::to_lower(portus::ecma_trim(written.substr(0, written.find(','))));
	if (proto != "http" && proto != "https") return origin;
	origin->protocol = proto + ":";
	if (origin->port == lapilli::url::default_port(origin->protocol)) origin->port.clear();
	return origin;
}

bool is_json(const Reply& reply) {
	return std::ranges::any_of(reply.headers, [](const auto& header) { return portus::to_lower(header.first) == "content-type" && header.second.contains("application/json"); });
}

void make_link_absolute(const RequestContext& ctx, Reply& reply) {
	if (!is_json(reply)) return;
	Json body = Json::parse(reply.body);
	if (!body.at("url").as_string().starts_with("/tabula/")) return;
	const std::optional<net::WebUrl> origin = page_origin(ctx);
	const std::optional<net::WebUrl> link = origin ? net::resolve_web_url(body.at("url").as_string(), *origin) : std::nullopt;
	if (!link) return;
	body.set("url", link->href());
	reply.body = body.dump();
}

http::Routes guarded(const EnvLookup& env, http::Routes routes, bool has_links) {
	for (portus::RouteDef& route : routes) {
		route.handler = [env, has_links, inner = std::move(route.handler)](RequestContext& ctx) {
			const bool is_local = is_local_mode(env);
			if (is_local && !is_same_page(ctx) && !http::is_extension_with_key(ctx, env)) return http::error_reply("local_tabula_only", 403);
			Reply reply = inner(ctx);
			if (is_local && has_links) make_link_absolute(ctx, reply);
			return reply;
		};
	}
	return routes;
}

}

http::Routes local_only(const EnvLookup& env, http::Routes routes) {
	return guarded(env, std::move(routes), false);
}

http::Routes local_only_with_links(const EnvLookup& env, http::Routes routes) {
	return guarded(env, std::move(routes), true);
}

}
