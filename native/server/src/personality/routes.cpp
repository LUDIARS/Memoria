// Domain: personality-export
#include "personality/routes.hpp"

#include <cstdint>
#include <optional>
#include <string>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "personality/features.hpp"
#include "personality/share_token.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"

namespace memoria::server::personality {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kWindowDays = 90;
constexpr std::int64_t kMsPerHour = 60 * 60 * 1000;
constexpr std::int64_t kWindowMs = kWindowDays * 24 * kMsPerHour;
constexpr double kMaxActivities = 2000;

bool is_enabled(db::Database& db) {
	return settings::feature_enabled(settings::load(db), "external_share_voluptas_personality_enabled");
}

Json status_view(db::Database& db) {
	const Json token = token_status(db);
	return Json::object({ { "enabled", is_enabled(db) }, { "hasToken", token.at("hasToken") }, { "issuedAt", token.at("issuedAt") }, { "expiresAt", token.at("expiresAt") } });
}

Reply change_settings(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::optional<Json> body = http::read_json(ctx);
	if (!body) return http::error_reply("invalid JSON body", 400);
	const Json& enabled = body->at("enabled");
	if (!enabled.is_bool()) return http::error_reply("enabled must be a boolean", 400);
	return database.with([&](db::Database& db) {
		settings::save(db, { { "features.external_share.voluptas_personality.enabled", enabled.as_bool() ? "1" : "0" } });
		return http::json_reply(status_view(db));
	});
}

Reply issue(db::SharedDatabase& database) {
	return database.with([](db::Database& db) {
		return is_enabled(db) ? http::json_reply(issue_token(db, portus::now_ms())) : http::error_reply("external_share_voluptas_personality is disabled", 400);
	});
}

//直近 90 日の中の時刻
std::optional<std::int64_t> time_in_window(const Json& written, std::int64_t now_ms) {
	const std::optional<std::int64_t> time = js::parse_date(written.as_string());
	return time && *time >= now_ms - kWindowMs && *time <= now_ms ? time : std::nullopt;
}

Json compute(const RouteDeps& deps, std::int64_t now_ms) {
	Inputs inputs;
	for (const std::vector<Json> tasks = deps.tasks(); const Json& task : tasks) {
		if (!time_in_window(task.at("created_at"), now_ms)) continue;
		inputs.tasks.push_back({ task.at("status").as_string() == "done", !task.at("due_at").as_string().empty(), task.at("category").as_string() });
	}
	const auto [diaries, activities] = deps.database.with([&](db::Database& db) {
		return std::pair(deps.diaries(db, js::local_date(now_ms - kWindowMs), js::local_date(now_ms)), deps.activities(db, kMaxActivities));
	});
	for (const Json& diary : diaries.items()) inputs.work_minutes.push_back(diary.at("work_minutes").as_number());
	for (const Json& activity : activities.items()) {
		const std::optional<std::int64_t> time = time_in_window(activity.at("occurred_at"), now_ms);
		if (!time) continue;
		inputs.activity_kinds.push_back(activity.at("kind").as_string());
		inputs.activity_hours.push_back(static_cast<int>(*time / kMsPerHour % 24));
	}
	return Json::object({
		{ "axes", personality_axes(inputs) }, { "sampleWindowDays", kWindowDays }, { "computedAt", js::iso_string(static_cast<double>(now_ms)) },
		{ "counts", Json::object({ { "tasks", inputs.tasks.size() }, { "diaries", inputs.work_minutes.size() }, { "activities", inputs.activity_kinds.size() } }) },
	});
}

//鍵の無い相手には、この口があることも教えない
Reply share(const RouteDeps& deps, const RequestContext& ctx) {
	constexpr std::string_view kScheme = "Bearer ";
	const std::string header = ctx.headers.combined("authorization").value_or("");
	const std::string presented(header.starts_with(kScheme) ? portus::ecma_trim(std::string_view(header).substr(kScheme.size())) : "");
	const std::int64_t now = portus::now_ms();
	const bool is_allowed = deps.database.with([&](db::Database& db) { return is_enabled(db) && is_valid_token(db, presented, now); });
	return is_allowed ? http::json_reply(compute(deps, now)) : http::error_reply("not found", 404);
}

}

http::Routes routes(const RouteDeps& deps) {
	db::SharedDatabase& database = deps.database;
	return {
		{ "GET", "/api/personality-export/status", [&database](RequestContext&) { return http::json_reply(database.with(status_view)); } },
		{ "PATCH", "/api/personality-export/settings", [&database](RequestContext& ctx) { return change_settings(database, ctx); } },
		{ "POST", "/api/personality-export/token", [&database](RequestContext&) { return issue(database); } },
		{ "DELETE", "/api/personality-export/token", [&database](RequestContext&) {
			database.with(revoke_token);
			return http::json_reply(Json::object({ { "ok", true } }));
		} },
		{ "GET", "/api/external/personality-features", [deps](RequestContext& ctx) { return share(deps, ctx); } },
	};
}

}
