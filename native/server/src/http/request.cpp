// Domain: http-api
#include "http/request.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#include <portus/text.hpp>

namespace memoria::server::http {

namespace {

constexpr std::size_t kMaxJsonDepth = 256;
constexpr double kMaxDays = 20'000;
constexpr double kMaxLimit = 10'000;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

}

std::optional<portus::Json> read_json(const portus::RequestContext& ctx) {
	portus::JsonParseLimits limits;
	limits.max_depth = kMaxJsonDepth;
	try {
		return portus::Json::parse(portus::utf8_decode_lossy(ctx.body), limits);
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

portus::Json read_json_object(const portus::RequestContext& ctx) {
	std::optional<portus::Json> body = read_json(ctx);
	return body && body->is_object() ? std::move(*body) : portus::Json::object();
}

bool asks_for_chain(const portus::RequestContext& ctx) {
	if (ctx.body.find("\"ctx\"") == std::string::npos) return false;	//ふつうの要求で、本文を二度読まない
	return read_json_object(ctx).at("ctx").is_object();
}

double number_param(const portus::RequestContext& ctx, std::string_view name) {
	return portus::js_number(text_param(ctx, name)).value_or(kNaN);
}

std::string text_param(const portus::RequestContext& ctx, std::string_view name) {
	return ctx.params.at(name).as_string();
}

double number_query(const portus::RequestContext& ctx, std::string_view name, double fallback) {
	const std::optional<std::string> text = text_query(ctx, name);
	if (!text) return fallback;
	const std::optional<double> value = portus::js_number(*text);
	if (!value || !std::isfinite(*value)) throw BadQuery(std::string(name) + " must be a number");
	if (name != "limit" && name != "offset") return *value;
	if (*value < 0 || *value != std::floor(*value)) throw BadQuery(std::string(name) + " must be a non-negative integer");
	return name == "limit" ? std::min(*value, kMaxLimit) : *value;
}

std::optional<std::string> text_query(const portus::RequestContext& ctx, std::string_view name) {
	std::optional<std::string> text = ctx.query_first(name);
	if (text && text->empty()) return std::nullopt;
	return text;
}

double number_query_or(const portus::RequestContext& ctx, std::string_view name, double fallback) {
	const double value = number_query(ctx, name, fallback);
	return value == 0 ? fallback : value;
}

double days_query(const portus::RequestContext& ctx, double fallback) {
	return std::clamp(number_query_or(ctx, "days", fallback), -kMaxDays, kMaxDays);
}

double days_param(const portus::Json& params, double fallback) {
	const portus::Json& written = params.at("days");
	const double days = written.is_string() ? portus::js_number(written.as_string()).value_or(kNaN) : written.is_number() ? written.as_number() : kNaN;
	return std::isfinite(days) && days != 0 ? std::clamp(days, -kMaxDays, kMaxDays) : fallback;
}

bool looks_like_date(std::string_view text) {
	constexpr std::string_view kForm = "dddd-dd-dd";
	return std::ranges::equal(text, kForm, [](char c, char form) { return form == 'd' ? c >= '0' && c <= '9' : c == form; });
}

std::optional<std::string> date_query(const portus::RequestContext& ctx, std::string_view name) {
	std::optional<std::string> text = text_query(ctx, name);
	if (!text || !looks_like_date(*text)) return std::nullopt;
	return text;
}

double js_min(double a, double b) {
	return std::isnan(a) || std::isnan(b) ? kNaN : std::min(a, b);
}

double js_max(double a, double b) {
	return std::isnan(a) || std::isnan(b) ? kNaN : std::max(a, b);
}

}
