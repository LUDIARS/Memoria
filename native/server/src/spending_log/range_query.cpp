// Domain: spending-log
#include "spending_log/range_query.hpp"

#include <cstdint>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::spending_log {

using portus::Json;

namespace {

constexpr int kDefaultRangeDays = 30;
constexpr int kMaxRangeDays = 366;
constexpr std::int64_t kMsPerDay = 86'400'000;
constexpr const char* kReversed = "date_from must be on or before date_to";

template <class Check>
std::optional<std::string> optional_text(const js::Spot& at, Check check) {
	return at.value() ? std::optional(check(at).as_string()) : std::nullopt;
}

}

Json query_fields(const portus::RequestContext& ctx, std::initializer_list<const char*> names) {
	Json out = Json::object();
	for (const char* name : names) {
		if (std::optional<std::string> value = ctx.query_first(name)) out.set(name, std::move(*value));
	}
	return out;
}

std::optional<Json> read_body(const portus::RequestContext& ctx) {
	return ctx.body.empty() ? Json::object() : http::read_json(ctx);
}

AskedRange read_dates(js::ShapeChecker& check, const js::Spot& at) {
	if (!check.object(at)) return {};
	const auto date = [&](const js::Spot& here) { return check.date(here); };
	AskedRange asked;
	asked.from = optional_text(at.key("date_from"), date);
	asked.to = optional_text(at.key("date_to"), date);
	return asked;
}

AskedRange read_range(js::ShapeChecker& check, const js::Spot& at) {
	AskedRange asked = read_dates(check, at);
	if (at.value()->is_object()) asked.currency = optional_text(at.key("currency"), [&](const js::Spot& here) { return check.text(here, { .min = 3, .max = 8 }); });
	return asked;
}

std::variant<DateRange, std::string> resolve_range(const AskedRange& asked, std::int64_t now_ms) {
	DateRange range{ asked.from.value_or(js::local_date_shifted(now_ms, 1 - kDefaultRangeDays)), asked.to.value_or(js::local_date(now_ms)) };
	if (range.from > range.to) return kReversed;
	const std::int64_t length = js::parse_date(range.to + "T00:00:00Z").value() - js::parse_date(range.from + "T00:00:00Z").value();
	if (length / kMsPerDay > kMaxRangeDays) return "date range must not exceed " + std::to_string(kMaxRangeDays) + " days";
	return range;
}

portus::Reply refusal(const js::ShapeChecker& check) {
	return http::error_reply(check.message(), 400);
}

}
