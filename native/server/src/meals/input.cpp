// Domain: environment-sensing
#include "meals/input.hpp"

#include <cmath>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/date_parse.hpp"
#include "settings/privacy.hpp"

namespace memoria::server::meals {

using portus::Json;

std::optional<double> read_calories(const Json& value) {
	std::optional<double> number;
	if (value.is_number()) number = value.as_number();
	else if (value.is_string() && non_empty(value.as_string())) number = portus::js_number(value.as_string());
	if (!number || !std::isfinite(*number)) return std::nullopt;
	return lapilli::js_math::js_round(*number);
}

std::optional<std::int64_t> read_time(const Json& value) {
	return value.is_string() ? js::parse_date(value.as_string()) : std::nullopt;
}

std::optional<std::string> non_empty(std::string_view text) {
	const std::string_view trimmed = portus::ecma_trim(text);
	return trimmed.empty() ? std::nullopt : std::optional(std::string(trimmed));
}

std::optional<Json> read_body(const portus::RequestContext& ctx) {
	std::optional<Json> body = http::read_json(ctx);
	return body && (body->is_object() || body->is_array()) ? body : std::nullopt;
}

bool is_on(db::Database& db, std::string_view name) {
	return settings::feature_enabled(settings::load(db), name);
}

portus::Reply meal_reply(const Json& meal, int status) {
	return http::json_reply(Json::object({ { "meal", meal } }), status);
}

}
