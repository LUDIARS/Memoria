// Domain: http-api
#include "http/route_table.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "http/middleware.hpp"
#include "http/reply.hpp"
#include "http/same_machine.hpp"
#include "http/scoped_access.hpp"

namespace memoria::server::http {

void append(Routes& table, Routes routes) {
	table.insert(table.end(), std::make_move_iterator(routes.begin()), std::make_move_iterator(routes.end()));
}

portus::Reply same_machine_refusal() {
	portus::Reply reply = error_reply("same-machine access required", 403);
	set_header(reply, "cache-control", "no-store");
	return reply;
}

namespace {

//allows が通した要求だけを inner へ渡す。断る応答も、溜めさせない
portus::Handler guarded(portus::Handler inner, std::function<std::optional<portus::Reply>(const portus::RequestContext&)> refuse) {
	return [inner = std::move(inner), refuse = std::move(refuse)](portus::RequestContext& ctx) {
		std::optional<portus::Reply> refusal = refuse(ctx);
		portus::Reply reply = refusal ? std::move(*refusal) : exceptions_to_500(ctx, [&] { return inner(ctx); });
		//ハンドラが自分で決めた cache-control は残す
		bool decided = false;
		for (const auto& [name, value] : reply.headers) decided = decided || name == "cache-control";
		if (!decided) set_header(reply, "cache-control", "no-store");
		return reply;
	};
}

std::optional<portus::Reply> refuse_other_machines(const portus::RequestContext& ctx) {
	if (is_same_machine(ctx)) return std::nullopt;
	return same_machine_refusal();
}

}

portus::RouteDef& route_named(Routes& routes, const RouteName& name) {
	const auto route = std::ranges::find_if(routes, [&](const portus::RouteDef& row) { return row.method == name.method && row.path == name.path; });
	if (route == routes.end()) throw std::logic_error("no such route: " + std::string(name.method) + " " + std::string(name.path));
	return *route;
}

Routes same_machine_only(Routes routes) {
	for (portus::RouteDef& route : routes) route.handler = guarded(std::move(route.handler), refuse_other_machines);
	return routes;
}

Routes same_machine_or_extension(Routes routes, std::span<const RouteName> names, const EnvLookup& env) {
	const auto refuse = [env](const portus::RequestContext& ctx) -> std::optional<portus::Reply> {
		if (is_same_machine(ctx) || is_extension_with_key(ctx, env)) return std::nullopt;
		if (!extension_origin(request_origin(ctx))) return same_machine_refusal();
		return error_reply("bookmark authorization required", 403);
	};
	std::vector<portus::Handler> inner;
	for (const RouteName& name : names) inner.push_back(route_named(routes, name).handler);
	routes = same_machine_only(std::move(routes));
	for (std::size_t i = 0; i < names.size(); ++i) route_named(routes, names[i]).handler = guarded(std::move(inner[i]), refuse);
	return routes;
}

}
