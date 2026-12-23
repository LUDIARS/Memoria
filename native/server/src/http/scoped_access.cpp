#include "http/scoped_access.hpp"

#include <optional>
#include <string>
#include <utility>

#include <portus/crypto.hpp>
#include <portus/text.hpp>
#include <portus/url.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"

namespace memoria::server::http {

namespace {

struct ScopeNames {
	const char* scope;
	const char* token_env;
	const char* other_token_env;
	const char* token_header;
};

ScopeNames names_of(Scope scope) {
	if (scope == Scope::admin) return { "admin", "MEMORIA_ADMIN_TOKEN", "MEMORIA_BOOKMARK_TOKEN", "x-memoria-admin-token" };
	return { "bookmark", "MEMORIA_BOOKMARK_TOKEN", "MEMORIA_ADMIN_TOKEN", "x-memoria-bookmark-token" };
}

bool is_extension_origin(std::string_view origin) {
	return portus::starts_with(origin, "chrome-extension://") || portus::starts_with(origin, "moz-extension://");
}

//ほかのサイトのページから来た要求か。TLS を中継する代理の後ろでも使えるように、http と https の違いは見ない
bool is_foreign_page(const RequestOrigin& request) {
	const std::string origin = request.origin.value_or("");
	if (origin.empty() || is_extension_origin(origin)) return false;
	portus::Url page;
	portus::Url target;
	if (!portus::parse_url(origin, page) || !portus::parse_url("http://" + request.host + "/", target)) return true;
	return (page.scheme != "http" && page.scheme != "https") || page.host_header() != target.host_header();
}

//"application/json" か "application/json; …"
bool is_json(std::string_view content_type) {
	constexpr std::string_view kJson = "application/json";
	if (portus::to_lower(content_type.substr(0, kJson.size())) != kJson) return false;
	const std::string_view rest = content_type.substr(kJson.size());
	const std::string_view parameters = portus::ecma_trim(rest);
	return rest.empty() || portus::starts_with(parameters, ";");
}

bool needs_json(const portus::RequestContext& ctx) {
	const bool writes = ctx.method == "POST" || ctx.method == "PATCH" || ctx.method == "PUT";
	return writes && !portus::ends_with(ctx.path, "/resummarize");
}

}

bool has_scoped_access(const RequestOrigin& request, std::string_view token, Scope scope, const EnvLookup& env) {
	if (is_foreign_page(request)) return false;
	if (is_direct_loopback(request)) return true;
	const ScopeNames names = names_of(scope);
	const std::string expected = env(names.token_env).value_or("");
	//2 つの鍵が同じ値だと、拡張の鍵で管理の口まで開いてしまう
	if (expected.empty() || token.empty() || env(names.other_token_env) == expected) return false;
	return portus::constant_time_equal(token, expected);
}

Routes require_scope(Routes routes, Scope scope, EnvLookup env) {
	for (portus::RouteDef& route : routes) {
		route.handler = [inner = std::move(route.handler), scope, env](portus::RequestContext& ctx) {
			const ScopeNames names = names_of(scope);
			const std::string token = ctx.headers.combined(names.token_header).value_or("");
			if (!has_scoped_access(request_origin(ctx), token, scope, env)) return error_reply(std::string(names.scope) + " authorization required", 403);
			if (needs_json(ctx) && !is_json(ctx.headers.get("content-type"))) return error_reply("application/json required", 415);
			return inner(ctx);
		};
	}
	return routes;
}

}
