// Domain: location-and-presence
#include "attendance/routes.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "settings/ingest_key.hpp"

namespace memoria::server::attendance {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kCheckedIn = "attendance.checked_in";
constexpr std::size_t kMaxSourceUnits = 50;
constexpr double kDefaultLimit = 50;
constexpr double kMaxLimit = 500;

std::string trimmed_string(const Json& value) {
	return std::string(portus::ecma_trim(value.as_string()));
}

Reply record(db::SharedDatabase& database, const Json& body) {
	if (const Json& type = body.at("type"); !type.is_null() && type != Json(kCheckedIn)) {
		return http::error_reply("unsupported type: " + js::to_string(type), 400);
	}
	const std::string user = trimmed_string(body.at("userId"));
	const std::string facility = trimmed_string(body.at("facilityId"));
	//項目が無いとき (undefined) の Number() は NaN。null の 0 とどちらも下で断る
	const double checked_in_at = js::to_number(body.at("checkedInAt"));
	if (user.empty()) return http::error_reply("userId required", 400);
	if (facility.empty()) return http::error_reply("facilityId required", 400);
	if (!std::isfinite(checked_in_at) || checked_in_at <= 0) return http::error_reply("checkedInAt (epoch ms) required", 400);

	//予約の無い来訪は reservationId が null。名前などの個人の情報は、来ても残さない
	const std::string reservation = trimmed_string(body.at("reservationId"));
	const std::string source = trimmed_string(body.at("source"));
	const auto result = database.with([&](db::Database& db) {
		return db::execute(db, R"sql(
			INSERT OR IGNORE INTO attendance_events (user_id, facility_id, checked_in_at, reservation_id, source, event_type)
			VALUES (?, ?, ?, ?, ?, 'attendance.checked_in'))sql", {
			user, facility, checked_in_at, reservation.empty() ? Json() : Json(reservation),
			source.empty() ? "aedilis" : js::slice_units(source, kMaxSourceUnits),
		});
	});
	return http::json_reply(Json::object({ { "ok", true }, { "id", result.last_insert_rowid }, { "deduped", result.changes == 0 } }));
}

Reply ingest(db::SharedDatabase& database, const EnvLookup& env, const RequestContext& ctx) {
	if (auto denied = settings::reject_ingest(settings::ingest_key(database.with(settings::load), env).value, ctx.headers)) return *denied;
	const std::optional<Json> body = http::read_json(ctx);
	if (!body || !js::truthy(*body)) return http::error_reply("invalid json", 400);
	return record(database, *body);
}

Reply recent(db::SharedDatabase& database, const RequestContext& ctx) {
	double limit = http::number_query(ctx, "limit", kDefaultLimit);
	if (std::isnan(limit) || limit == 0) limit = kDefaultLimit;
	limit = std::clamp(limit, 1.0, kMaxLimit);
	const std::optional<std::string> facility = http::text_query(ctx, "facility");
	Json items = database.with([&](db::Database& db) {
		if (!facility) {
			return db::select_all(db, R"sql(
				SELECT id, user_id, facility_id, checked_in_at, reservation_id, source, event_type, ingested_at FROM attendance_events
				ORDER BY checked_in_at DESC LIMIT ?)sql", { limit });
		}
		return db::select_all(db, R"sql(
			SELECT id, user_id, facility_id, checked_in_at, reservation_id, source, event_type, ingested_at FROM attendance_events
			WHERE facility_id = ? ORDER BY checked_in_at DESC LIMIT ?)sql", { *facility, limit });
	});
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

}

http::Routes routes(db::SharedDatabase& database, EnvLookup env) {
	return {
		portus::RouteDef("POST", "/api/attendance/ingest", [&database, env = std::move(env)](RequestContext& ctx) { return ingest(database, env, ctx); }),
		portus::RouteDef("GET", "/api/attendance/recent", [&database](RequestContext& ctx) { return recent(database, ctx); }),
	};
}

}
