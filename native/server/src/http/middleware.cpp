// Domain: http-api
#include "http/middleware.hpp"

#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/same_machine.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::http {

using portus::Next;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::pair<const char*, const char*> kSecurityHeaders[] = {
	{ "origin-agent-cluster", "?1" },
	{ "referrer-policy", "no-referrer" },
	{ "strict-transport-security", "max-age=15552000; includeSubDomains" },
	{ "x-content-type-options", "nosniff" },
	{ "x-dns-prefetch-control", "off" },
	{ "x-download-options", "noopen" },
	{ "x-frame-options", "SAMEORIGIN" },
	{ "x-permitted-cross-domain-policies", "none" },
	{ "x-xss-protection", "0" },
};

bool is_api_path(std::string_view path) {
	return path == "/api" || portus::starts_with(path, "/api/");
}

//"content-type, x-a" → "content-type,x-a"
std::string compact_list(std::string_view value) {
	std::string out;
	for (const std::string& item : portus::split(value, ',')) {
		if (!out.empty()) out += ',';
		out += portus::trim(item);
	}
	return out;
}

Reply preflight(const RequestContext& ctx) {
	Reply reply = text_reply("", 204);
	set_header(reply, "access-control-allow-methods", "GET,POST,PUT,PATCH,DELETE,OPTIONS");
	if (const auto requested = ctx.headers.combined("access-control-request-headers"); requested && !requested->empty()) {
		set_header(reply, "access-control-allow-headers", compact_list(*requested));
		set_header(reply, "vary", "Access-Control-Request-Headers");
	}
	return reply;
}

}

void add_security_headers(Reply& reply) {
	for (const auto& [name, value] : kSecurityHeaders) set_header(reply, name, value);
}

void add_extension_cors(Reply& reply, const RequestContext& ctx) {
	const std::optional<std::string> reader = extension_origin(request_origin(ctx));
	if (!reader || !is_api_path(ctx.path)) return;
	set_header(reply, "access-control-allow-origin", *reader);
	reply.headers.emplace_back("vary", "Origin");
}

Reply security_headers(RequestContext&, const Next& next) {
	Reply reply = next();
	add_security_headers(reply);
	return reply;
}

Reply extension_cors(RequestContext& ctx, const Next& next) {
	Reply reply = is_api_path(ctx.path) && ctx.method == "OPTIONS" ? preflight(ctx) : next();
	add_extension_cors(reply, ctx);
	return reply;
}

Reply exceptions_to_500(RequestContext& ctx, const Next& next) {
	try {
		return next();
	} catch (const BadQuery& error) {
		return error_reply(error.what(), 400);
	} catch (const std::exception& error) {
		ctx.log.error(std::string("handler failed: ") + error.what());
		return internal_error_reply();
	} catch (const runtime::Stopped&) {
		return error_reply("stopping", 503);
	}
}

}
