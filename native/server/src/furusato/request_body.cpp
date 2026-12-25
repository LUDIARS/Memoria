// Domain: furusato-gifts
#include "furusato/request_body.hpp"

#include <cmath>
#include <optional>
#include <utility>

#include <lapilli/js_math.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"

namespace memoria::server::furusato {

using portus::Json;

Json read_body(const portus::RequestContext& ctx) {
	std::optional<Json> body = http::read_json(ctx);
	if (body && body->is_null()) throw NullBody();
	return body ? std::move(*body) : Json::object();
}

Json text_or_null(const Json& body, const char* key) {
	const Json& value = body.at(key);
	return value.is_string() ? value : Json();
}

Json rounded_or_null(const Json& body, const char* key) {
	const Json& value = body.at(key);
	return value.is_number() && std::isfinite(value.as_number()) ? Json(lapilli::js_math::js_round(value.as_number())) : Json();
}

portus::Reply refusal(const char* message, int status) {
	return http::json_reply(Json::object({ { "ok", false }, { "error", message } }), status);
}

}
