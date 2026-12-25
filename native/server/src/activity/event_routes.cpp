// Domain: activity-tracking
#include "activity/event_routes.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>

#include <portus/util.hpp>

#include "activity/events.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/text.hpp"

namespace memoria::server::activity {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::array<std::string_view, 4> kSentKinds = { "git_commit", "claude_code_prompt", "gemini_prompt", "codex_prompt" };
constexpr std::size_t kMaxSourceUnits = 500;
constexpr std::size_t kMaxRefUnits = 200;
constexpr std::size_t kMaxContentUnits = 4000;
constexpr double kDefaultLimit = 200;
constexpr double kMaxLimit = 1000;
constexpr double kDefaultPageSize = 100;

std::optional<std::string> short_text(const Json& value, std::size_t units) {
	if (!value.is_string()) return std::nullopt;
	return js::slice_units(value.as_string(), units);
}

Reply record_sent(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::optional<Json> body = http::read_json(ctx);
	if (!body) return http::error_reply("invalid json", 400);
	const std::string kind = body->at("kind").is_null() ? "" : js::to_string(body->at("kind"));
	if (kind.empty()) return http::error_reply("kind required", 400);
	if (std::ranges::find(kSentKinds, kind) == kSentKinds.end()) return http::error_reply("unknown kind: " + kind, 400);
	//コミットは +09:00、AI への指示は Z で来る。文字のまま並べるので、書く前に UTC に揃える
	const std::string& sent_time = body->at("occurred_at").as_string();
	const std::optional<std::string> occurred_at = js::as_iso_time(sent_time.empty() ? portus::iso_time(portus::now_ms()) : sent_time);
	if (!occurred_at) return http::error_reply("occurred_at must be a time", 400);
	const Json& metadata = body->at("metadata");
	const NewEvent event = {
		.kind = kind,
		.occurred_at = *occurred_at,
		.source = short_text(body->at("source"), kMaxSourceUnits),
		.ref_id = short_text(body->at("ref_id"), kMaxRefUnits),
		.content = short_text(body->at("content"), kMaxContentUnits),
		.metadata = metadata.is_object() || metadata.is_array() ? std::optional(metadata) : std::nullopt,
	};
	const Recorded recorded = database.with([&](db::Database& db) { return record(db, event); });
	return http::json_reply(Json::object({ { "ok", true }, { "id", recorded.id }, { "deduped", !recorded.is_new } }));
}

Reply list(db::SharedDatabase& database, const RequestContext& ctx) {
	std::optional<std::string> kind = http::text_query(ctx, "kind");
	if (kind && !is_listed_kind(*kind)) kind.reset();
	if (!http::text_query(ctx, "date")) {
		const double limit = std::min(http::number_query_or(ctx, "limit", kDefaultLimit), kMaxLimit);
		return http::json_reply(Json::object({ { "items", database.with([&](db::Database& db) { return recent(db, kind, limit); }) } }));
	}
	const std::optional<std::string> date = http::date_query(ctx, "date");
	if (!date) return http::error_reply("invalid date", 400);
	const double limit = http::number_query_or(ctx, "limit", kDefaultPageSize);
	const double offset = http::number_query_or(ctx, "offset", 0);
	const Json page = database.with([&](db::Database& db) { return page_on(db, *date, kind, limit, offset); });
	Json out = Json::object({ { "date", *date }, { "kind", kind ? Json(*kind) : Json() } });
	for (const auto& [name, value] : page.members()) out.set(name, value);
	return http::json_reply(out);
}

}

http::Routes event_routes(db::SharedDatabase& database) {
	return {
		portus::RouteDef("POST", "/api/activity/event", [&database](RequestContext& ctx) { return record_sent(database, ctx); }),
		portus::RouteDef("GET", "/api/activity/events", [&database](RequestContext& ctx) { return list(database, ctx); }),
	};
}

}
