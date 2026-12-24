// Domain: http-api
#include "http/route_table.hpp"

#include <iterator>
#include <utility>

#include "http/middleware.hpp"
#include "http/reply.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::http {

void append(Routes& table, Routes routes) {
	table.insert(table.end(), std::make_move_iterator(routes.begin()), std::make_move_iterator(routes.end()));
}

portus::Reply same_machine_refusal() {
	portus::Reply reply = error_reply("same-machine access required", 403);
	set_header(reply, "cache-control", "no-store");
	return reply;
}

Routes same_machine_only(Routes routes) {
	for (portus::RouteDef& route : routes) {
		route.handler = [inner = std::move(route.handler)](portus::RequestContext& ctx) {
			portus::Reply reply = is_same_machine(ctx) ? exceptions_to_500(ctx, [&] { return inner(ctx); }) : same_machine_refusal();
			//ハンドラが自分で決めた cache-control は残す
			bool decided = false;
			for (const auto& [name, value] : reply.headers) decided = decided || name == "cache-control";
			if (!decided) set_header(reply, "cache-control", "no-store");
			return reply;
		};
	}
	return routes;
}

}
