// Domain: http-api
#include "http/scoped_access.hpp"

#include <string_view>
#include <utility>

#include <portus/crypto.hpp>
#include <portus/text.hpp>
#include <portus/url.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"

namespace memoria::server::http {

namespace {

struct ScopeNames {
	const char* label;
	const char* env;
	const char* other_env;
	const char* header;
};

ScopeNames names_of(Scope scope) {
	if (scope == Scope::admin) return { "admin", "MEMORIA_ADMIN_TOKEN", "MEMORIA_BOOKMARK_TOKEN", "x-memoria-admin-token" };
	return { "bookmark", "MEMORIA_BOOKMARK_TOKEN", "MEMORIA_ADMIN_TOKEN", "x-memoria-bookmark-token" };
}

//拡張機能の出所はここでは通し、鍵で確かめる (直接の loopback の判定では、同じ出所にならない)
bool is_acceptable_origin(const RequestOrigin& request) {
	if (!request.origin || request.origin->empty()) return true;
	const std::string& origin = *request.origin;
	if (origin == "null") return false;
	if (portus::starts_with(origin, "chrome-extension://") || portus::starts_with(origin, "moz-extension://")) return true;
	portus::Url page;
	portus::Url target;
	if (!portus::parse_url(origin, page) || !portus::parse_url("http://" + request.host + "/", target)) return false;
	return (page.scheme == "http" || page.scheme == "https") && page.host_header() == target.host_header();
}

bool has_valid_token(const std::optional<std::string>& offered, const ScopeNames& names, const EnvLookup& env) {
	const std::string expected = env(names.env).value_or("");
	//2 つの鍵が同じ値なら、用途を分けられていないので、どちらも使わせない
	if (expected.empty() || !offered || offered->empty() || expected == env(names.other_env).value_or("")) return false;
	return portus::constant_time_equal(expected, *offered);
}

bool is_json_content(const portus::Headers& headers) {
	constexpr std::string_view kType = "application/json";
	const std::string value = portus::to_lower(headers.combined("content-type").value_or(""));
	if (!portus::starts_with(value, kType)) return false;
	const std::string_view rest = std::string_view(value).substr(kType.size());
	return rest.empty() || portus::starts_with(portus::ecma_trim(rest), ";");
}

bool needs_json(const portus::RequestContext& ctx) {
	return (ctx.method == "POST" || ctx.method == "PATCH" || ctx.method == "PUT") && !portus::ends_with(ctx.path, "/resummarize");
}

}

bool has_scoped_access(const RequestOrigin& request, const std::optional<std::string>& offered_token, Scope scope, const EnvLookup& env) {
	return is_acceptable_origin(request) && (is_direct_loopback(request) || has_valid_token(offered_token, names_of(scope), env));
}

bool is_extension_with_key(const portus::RequestContext& ctx, const EnvLookup& env) {
	const ScopeNames names = names_of(Scope::bookmark);
	return extension_origin(request_origin(ctx)).has_value() && has_valid_token(ctx.headers.combined(names.header), names, env);
}

std::string refusal_of(Scope scope) {
	return std::string(names_of(scope).label) + " authorization required";
}

Routes require_scope(Scope scope, const EnvLookup& env, Routes routes) {
	for (portus::RouteDef& route : routes) {
		route.handler = [scope, env, inner = std::move(route.handler)](portus::RequestContext& ctx) {
			const ScopeNames names = names_of(scope);
			if (!has_scoped_access(request_origin(ctx), ctx.headers.combined(names.header), scope, env)) {
				return error_reply(refusal_of(scope), 403);
			}
			if (needs_json(ctx) && !is_json_content(ctx.headers)) return error_reply("application/json required", 415);
			return inner(ctx);
		};
	}
	return routes;
}

}
