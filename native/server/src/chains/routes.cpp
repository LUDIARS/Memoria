// Domain: service-runtime
#include "chains/routes.hpp"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <portus/chain_json.hpp>

#include "chains/refusal.hpp"
#include "http/machine_names.hpp"
#include "http/request.hpp"
#include "http/reply.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::chains {

using portus::ChainHttpAnswer;
using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

Reply reply_of(ChainHttpAnswer answer) {
	return Reply(answer.status, std::move(answer.body), { { "content-type", "application/json" }, { "cache-control", "no-store" } });
}

ChainHttpAnswer bad_request(const std::string& problem) {
	return portus::chain_http_refusal(400, { portus::to_string(portus::ChainError::invalid_argument), false, problem });
}

//動いていなければ、チェーンの番号は null
Reply show_running(Ledger& ledger, const RequestContext& ctx) {
	const std::optional<std::string> root = http::text_query(ctx, "operation");
	if (!root) return reply_of(bad_request("operation required"));
	const std::optional<portus::ChainKey> key = ledger.watch(http::is_same_machine(ctx), *root, http::text_query(ctx, "target").value_or(""));
	Reply reply = http::json_reply(Json::object({ { "chain", key ? Json(key->chain) : Json() }, { "call", key ? Json(key->call) : Json() } }));
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

ChainHttpAnswer begin(const RequestContext& ctx, std::string_view body, const Operation& operation, const Prepare& prepare, Ledger& ledger) {
	auto start = portus::parse_chain_start(body);
	if (!start.value) return bad_request(start.problem);
	Json params = std::move(start.value->params);
	for (const auto& [name, value] : ctx.params.members()) params.set(name, value);
	try {
		return ledger.begin(operation, start.value->context, params, prepare(ctx, params));
	} catch (const Refusal& refusal) {
		return portus::chain_http_refusal(refusal.status(), { refusal.code(), false, refusal.what() });
	}
}

}

portus::RouteDef with_chain(portus::RouteDef route, Operation operation, Prepare prepare, Ledger& ledger) {
	return with_chain(std::move(route), std::move(operation), std::move(prepare), ledger, [](const RequestContext& ctx) {
		return http::asks_for_chain(ctx) ? std::optional(ctx.body) : std::nullopt;
	});
}

portus::RouteDef with_chain(portus::RouteDef route, Operation operation, Prepare prepare, Ledger& ledger, ReadStart read_start) {
	ledger.declare(operation);
	route.meta.set(http::kChainMeta, true);
	route.handler = [today = std::move(route.handler), operation = std::move(operation), prepare = std::move(prepare), read_start = std::move(read_start), &ledger](RequestContext& ctx) {
		const std::optional<std::string> body = read_start(ctx);
		return body ? reply_of(begin(ctx, *body, operation, prepare, ledger)) : today(ctx);
	};
	return route;
}

portus::RouteDef chain_only(const char* path, Operation operation, Prepare prepare, Ledger& ledger) {
	return with_chain({ "POST", path, [](RequestContext&) { return http::text_reply("404 Not Found", 404); } }, std::move(operation), std::move(prepare), ledger);
}

http::Routes routes(Ledger& ledger) {
	return {
		{ "GET", "/api/chains/running", [&ledger](RequestContext& ctx) { return show_running(ledger, ctx); } },
		{ "GET", "/api/chains/{chain}/{call}", [&ledger](RequestContext& ctx) {
			const auto request = portus::parse_chain_http_read(http::text_param(ctx, "chain"), http::text_param(ctx, "call"), ctx.raw_query);
			return reply_of(request.value ? ledger.read(http::is_same_machine(ctx), *request.value) : bad_request(request.problem));
		} },
		{ "POST", "/api/chains/{chain}/{call}/cancel", [&ledger](RequestContext& ctx) {
			const auto request = portus::parse_chain_http_cancel(http::text_param(ctx, "chain"), http::text_param(ctx, "call"), ctx.body);
			return reply_of(request.value ? ledger.cancel(http::is_same_machine(ctx), *request.value) : bad_request(request.problem));
		} },
	};
}

portus::WebSocketUpgradeOptions share_socket(portus::WebSocketUpgradeOptions options, Ledger& ledger) {
	options.authorize = [inner = std::move(options.authorize)](const portus::RequestHead& head, std::string_view remote_address) -> std::optional<Json> {
		std::optional<Json> allowed = inner(head, remote_address);
		if (!allowed) return std::nullopt;
		const bool is_same_machine = http::is_same_machine(http::request_origin(head.headers, remote_address), http::current_machine_names());
		return Json::array({ std::move(*allowed), is_same_machine });
	};
	options.on_connection = [inner = std::move(options.on_connection), &ledger](const std::shared_ptr<portus::WebSocket>& socket, const portus::RequestHead& head, const Json& allowed) {
		inner(socket, head, allowed.items().at(0));
		ledger.join_screen(socket, allowed.items().at(1).as_bool());
	};
	return options;
}

}
