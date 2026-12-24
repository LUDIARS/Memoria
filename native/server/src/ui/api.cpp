// Domain: web-frontend
#include "ui/api.hpp"

#include <cstddef>
#include <utility>

#include "http/middleware.hpp"
#include "http/reply.hpp"
#include "js/coerce.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kFirstFailure = 400;
constexpr std::size_t kMaxJsonDepth = 256;

portus::RouterOptions same_as_server() {
	portus::RouterOptions options;
	options.strict_paths = true;
	return options;
}

//本文の形と長さは、画面のフォームのものではなく、渡すもので付け直す
portus::Headers headers_for(const portus::Headers& from, const std::optional<ApiBody>& body) {
	portus::Headers out;
	for (const auto& [name, value] : from.all()) {
		if (name != "content-type" && name != "content-length") out.add(name, value);
	}
	if (body) {
		out.add("content-type", body->content_type);
		out.add("content-length", std::to_string(body->text.size()));
	}
	return out;
}

std::string failure_message(const Reply& reply) {
	try {
		const Json body = Json::parse(reply.body);
		for (const char* key : { "error", "reason" }) {
			if (const std::string message = js::to_string(body.at(key)); message != "null") return message;
		}
	} catch (const portus::JsonError&) {
		//下で本文をそのまま使う
	}
	return reply.body.empty() ? "status " + std::to_string(reply.status) : reply.body;
}

}

Api::Api(http::Routes routes, RecordFailure record_failure) : router_(std::move(routes), same_as_server()), record_failure_(std::move(record_failure)) {}

Reply Api::call(const RequestContext& from, const std::string& method, const std::string& address, std::optional<ApiBody> body) const {
	const std::optional<portus::RouteMatch> found = router_.match(method, address);
	if (!found) throw std::logic_error("the UI called an API that does not exist: " + method + " " + address);

	RequestContext ctx;		//from を丸ごと写すと、大きな本文まで写る
	ctx.req_id = from.req_id;
	ctx.method = method;
	ctx.target = address;
	ctx.path = address.substr(0, address.find('?'));
	ctx.remote_addr = from.remote_addr;
	ctx.headers = headers_for(from.headers, body);
	ctx.route = found->def;
	ctx.params = found->params;
	ctx.query = found->query;
	ctx.raw_query = found->raw_query;
	if (body) ctx.body = std::move(body->text);
	ctx.log = from.log;
	ctx.disconnected = from.disconnected;

	Reply reply = http::exceptions_to_500(ctx, [&] { return found->def->handler(ctx); });
	if (reply.status >= kFirstFailure) record_failure_(method, ctx.path, reply.status, ctx.log);
	return reply;
}

Json accepted_json(const Reply& reply) {
	if (reply.status >= kFirstFailure) throw Refused(reply.status, failure_message(reply));
	try {
		return Json::parse(reply.body, kMaxJsonDepth);
	} catch (const portus::JsonError&) {
		return {};
	}
}

}
