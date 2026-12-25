// Domain: location-and-presence
#include "locations/routes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "locations/compress.hpp"
#include "locations/decimate.hpp"
#include "locations/sent_fix.hpp"
#include "locations/store.hpp"
#include "settings/ingest_key.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"

namespace memoria::server::locations {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kDecimateKey = "tracks.decimate_meters";
constexpr const char* kPolylineKey = "tracks.show_polyline";
constexpr double kMaxDecimateM = 1000;
constexpr double kDefaultRecent = 50;
constexpr double kMaxRecent = 500;
constexpr double kPoolPerPoint = 30;		//間引いても limit 個残るように、多めに読む
constexpr double kMaxPool = 1500;
constexpr double kDefaultDays = 365;
constexpr double kMaxDays = 3650;
constexpr double kDefaultBatch = 100;
constexpr double kMaxBatch = 500;
constexpr double kDefaultStepMs = 150;
constexpr double kMaxStepMs = 1000;

settings::Values load_settings(const RouteDeps& deps) {
	return deps.database.with(settings::load);
}

//記録を変える口は、機能が切ってあれば断る
std::optional<Reply> refuse_disabled(const settings::Values& values) {
	if (settings::feature_enabled(values, "tracks_enabled")) return std::nullopt;
	return http::error_reply("tracks are disabled", 403);
}

std::optional<Reply> refuse_sender(const RouteDeps& deps, const RequestContext& ctx) {
	const settings::Values values = load_settings(deps);
	if (auto refused = refuse_disabled(values)) return refused;
	return settings::reject_ingest(settings::ingest_key(values, deps.env).value, ctx.headers);
}

bool is_visible(const RouteDeps& deps) {
	return settings::feature_enabled(load_settings(deps), "tracks_visible");
}

Reply ingest(const RouteDeps& deps, const RequestContext& ctx) {
	if (auto refused = refuse_sender(deps, ctx)) return *refused;
	const auto sent = read_sent_fix(http::read_json(ctx).value_or(Json()), ctx.headers.combined("x-limit-d"), portus::now_ms());
	if (const auto* reason = std::get_if<std::string>(&sent)) return http::error_reply(*reason, 400);
	const Stored stored = deps.inbox.accept(std::get<Fix>(sent));
	Reply reply = http::json_reply(Json::array());		//OwnTracks は、友だちの位置などの配列が返るものと思っている
	http::set_header(reply, "x-memoria-insert-id", std::to_string(stored.id));
	http::set_header(reply, "x-memoria-insert-skipped", stored.outcome == Outcome::duplicate ? "true" : "false");
	return reply;
}

Reply track_settings(const RouteDeps& deps) {
	const settings::Values values = load_settings(deps);
	const double decimate_m = values.number(kDecimateKey, 0);
	return http::json_reply(Json::object({
		{ "decimate_meters", std::isfinite(decimate_m) ? decimate_m : 0 }, { "show_polyline", values.find(kPolylineKey).value_or("true") == "true" },
	}));
}

Reply change_track_settings(const RouteDeps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	settings::Patch patch;
	if (const Json* sent = body.find("decimate_meters")) {
		const double decimate_m = js::to_number(*sent);
		if (!(decimate_m >= 0 && decimate_m <= kMaxDecimateM)) return http::error_reply("decimate_meters must be 0-1000", 400);
		patch.insert_or_assign(kDecimateKey, js::to_string(Json(decimate_m)));
	}
	if (const Json* sent = body.find("show_polyline")) patch.insert_or_assign(kPolylineKey, js::truthy(*sent) ? "true" : "false");
	const settings::Values values = deps.database.with([&](db::Database& db) {
		if (!patch.empty()) settings::save(db, patch);
		return settings::load(db);
	});
	//線の既定が GET と違うのは Node 版のとおり
	return http::json_reply(Json::object({ { "decimate_meters", values.number(kDecimateKey, 0) }, { "show_polyline", values.text(kPolylineKey) == "true" } }));
}

Reply recent(const RouteDeps& deps, const RequestContext& ctx) {
	const settings::Values values = load_settings(deps);
	if (!settings::feature_enabled(values, "tracks_visible")) {
		return http::json_reply(Json::object({ { "points", Json::array() }, { "decimated", 0 }, { "pool", 0 } }));
	}
	const double limit = http::js_min(kMaxRecent, http::js_max(1, http::number_query(ctx, "limit", kDefaultRecent)));
	const double decimate_m = http::js_max(0, http::number_query(ctx, "decimate", values.number(kDecimateKey, 0)));
	const double pool = http::js_max(limit, http::js_min(kMaxPool, limit * kPoolPerPoint));
	const Json rows = deps.database.with([&](db::Database& db) { return newest(db, http::text_query(ctx, "device"), pool); });
	const auto answer = [&](Json points, double decimated) {
		return http::json_reply(Json::object({ { "points", std::move(points) }, { "decimated", decimated }, { "pool", rows.items().size() } }));
	};
	if (decimate_m > 0) return answer(decimate(rows, decimate_m, limit), decimate_m);
	const std::size_t count = std::min(rows.items().size(), static_cast<std::size_t>(limit));
	return answer(Json(Json::Array(rows.items().begin(), rows.items().begin() + static_cast<std::ptrdiff_t>(count))), 0);
}

Reply latest_point(const RouteDeps& deps) {
	return http::json_reply(Json::object({ { "point", is_visible(deps) ? deps.database.with(latest) : Json() } }));
}

Reply day_view(const RouteDeps& deps, const RequestContext& ctx) {
	const std::optional<std::string> date = http::date_query(ctx, "date");
	if (!date) return http::error_reply("date must be YYYY-MM-DD", 400);
	return deps.database.with([&](db::Database& db) {
		return http::json_reply(Json::object({ { "date", *date }, { "points", list_for_date(db, *date) }, { "transit_rides", transit_rides_for_date(db, *date) } }));
	});
}

Reply list(const RouteDeps& deps, const RequestContext& ctx) {
	if (!is_visible(deps)) return http::json_reply(Json::object({ { "points", Json::array() } }));
	if (http::text_query(ctx, "date")) return day_view(deps, ctx);
	const Range range{ ctx.query_first("from"), ctx.query_first("to"), ctx.query_first("device") };
	Json out = Json::object();
	if (range.from) out.set("from", *range.from);
	if (range.to) out.set("to", *range.to);
	out.set("deviceId", range.device_id ? Json(*range.device_id) : Json());
	out.set("points", deps.database.with([&](db::Database& db) { return list_range(db, range); }));
	return http::json_reply(out);
}

Reply days(const RouteDeps& deps, const RequestContext& ctx) {
	if (!is_visible(deps)) return http::json_reply(Json::object({ { "days", Json::array() } }));
	const double limit = std::min(http::number_query_or(ctx, "limit", kDefaultDays), kMaxDays);
	return http::json_reply(Json::object({ { "days", deps.database.with([&](db::Database& db) { return list_days(db, limit); }) } }));
}

Reply remove_old(const RouteDeps& deps, const RequestContext& ctx) {
	if (auto refused = refuse_sender(deps, ctx)) return *refused;
	//文字のまま比べて消すので、時刻でない値 (today など) を通すと全部が消える
	const std::optional<std::string> sent = http::text_query(ctx, "older_than");
	const std::optional<std::string> older_than = sent ? js::as_iso_time(*sent) : std::nullopt;
	if (!older_than) return http::error_reply("older_than (ISO) required", 400);
	return http::json_reply(Json::object({ { "removed", deps.database.with([&](db::Database& db) { return remove_older_than(db, *older_than); }) } }));
}

Reply resolve_all(const RouteDeps& deps, const RequestContext& ctx) {
	if (auto refused = refuse_disabled(load_settings(deps))) return *refused;
	const Json body = http::read_json_object(ctx);
	const auto number = [&](const char* name, double fallback) { return body.at(name).is_null() ? fallback : js::to_number(body.at(name)); };
	const double limit = http::js_min(kMaxBatch, http::js_max(1, number("limit", kDefaultBatch)));
	const double step_ms = http::js_min(kMaxStepMs, http::js_max(0, number("step_ms", kDefaultStepMs)));
	const bool is_reset = body.at("reset") == Json(true) || body.at("reset") == Json(1);
	const std::int64_t reset = is_reset ? deps.database.with(forget_failed_places) : 0;
	//二つが同時に動くと、同じ点を両方が調べる
	const std::unique_lock running(*deps.resolving, std::try_to_lock);
	if (!running.owns_lock()) return http::error_reply("場所の名前を調べている途中です", 409);
	Json result = deps.place_names.resolve_batch(limit, step_ms);
	result.set("reset", reset);
	return http::json_reply(result);
}

Reply compress(const RouteDeps& deps, const RequestContext& ctx) {
	if (auto refused = refuse_disabled(load_settings(deps))) return *refused;
	const Json body = http::read_json_object(ctx);
	std::optional<std::string> device_id = js::string_only(body.at("device_id"));
	if (device_id && device_id->empty()) device_id.reset();
	const double sent = js::to_number(body.at("threshold"));
	const double threshold_m = std::isfinite(sent) && sent > 0 ? sent : kStationaryM;
	return http::json_reply(deps.database.with([&](db::Database& db) { return compress_history(db, device_id, threshold_m); }));
}

}

http::Routes routes(RouteDeps deps) {
	deps.resolving = std::make_shared<std::mutex>();
	const auto route = [&deps](const char* method, const char* path, Reply (*handle)(const RouteDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handle](RequestContext& ctx) { return handle(deps, ctx); });
	};
	const auto plain = [&deps](const char* path, Reply (*handle)(const RouteDeps&)) {
		return portus::RouteDef("GET", path, [deps, handle](RequestContext&) { return handle(deps); });
	};
	return {
		route("POST", "/api/locations/ingest", ingest),
		plain("/api/tracks/settings", track_settings),
		route("PATCH", "/api/tracks/settings", change_track_settings),
		route("GET", "/api/locations/recent", recent),
		plain("/api/locations/latest", latest_point),
		route("GET", "/api/locations", list),
		route("GET", "/api/locations/days", days),
		route("DELETE", "/api/locations", remove_old),
		plain("/api/locations/resolve-debug", [](const RouteDeps& own) { return http::json_reply(own.place_names.recent_errors()); }),
		route("POST", "/api/locations/resolve-all", resolve_all),
		route("POST", "/api/locations/compress", compress),
	};
}

}
