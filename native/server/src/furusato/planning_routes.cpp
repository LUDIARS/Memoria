// Domain: furusato-gifts
#include <algorithm>
#include <exception>
#include <functional>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "furusato/limit_estimate.hpp"
#include "furusato/records.hpp"
#include "furusato/request_body.hpp"
#include "furusato/routes.hpp"
#include "furusato/schema.hpp"
#include "furusato/suggestion_prompt.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/local_time.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::furusato {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

double this_year() {
	return js::local_time(portus::now_ms()).year;
}

//書かれていて、形の合う項目だけ
Json settings_patch(const Json& body) {
	constexpr double kMaxInsuranceRate = 0.3;
	Json patch = Json::object();
	for (const char* key : { "annual_income_yen", "dependents_general", "dependents_specific", "other_deductions_yen" }) {
		if (const Json amount = rounded_or_null(body, key); amount.is_number()) patch.set(key, std::max(0.0, amount.as_number()));
	}
	const Json& status = body.at("marital_status");
	if (status == Json("single") || status == Json("spouse_deduction")) patch.set("marital_status", status);
	if (const Json& rate = body.at("social_insurance_rate"); rate.is_number()) patch.set("social_insurance_rate", std::clamp(rate.as_number(), 0.0, kMaxInsuranceRate));
	return patch;
}

Reply settings_reply(const Json& settings) {
	return http::json_reply(Json::object({ { "settings", settings }, { "limit", estimate_limit(settings) } }));
}

Reply simulate(const GiftAppDeps& deps, const RequestContext& ctx) {
	const Json patch = settings_patch(read_body(ctx));
	Json settings = deps.database.with(load_settings);
	for (const auto& [key, value] : patch.members()) settings.set(key, value);
	return http::json_reply(Json::object({ { "limit", estimate_limit(settings) } }));
}

Reply summarize_year(const GiftAppDeps& deps, const RequestContext& ctx) {
	const double year = http::number_query(ctx, "year", this_year());
	return deps.database.with([&](db::Database& db) {
		const double limit = estimate_limit(load_settings(db)).at("limitYen").as_number();
		const double donated = donated_in(db, year);
		return http::json_reply(Json::object({
			{ "year", year }, { "totalDonatedYen", donated }, { "limitYen", limit }, { "remainingYen", std::max(limit - donated, 0.0) }, { "years", years_with_gifts(db) },
		}));
	});
}

Reply suggest(const GiftAppDeps& deps, const RequestContext& ctx) {
	const Json written_year = rounded_or_null(read_body(ctx), "year");
	const double year = written_year.is_number() ? written_year.as_number() : this_year();
	const std::string prompt = suggestion_prompt(deps.database.with([&](db::Database& db) {
		const double limit = estimate_limit(load_settings(db)).at("limitYen").as_number();
		return SuggestionMaterial{ year, limit, donated_in(db, year), list_gifts(db, year), list_bookmarks(db, "watching") };
	}));
	try {
		std::string body(portus::ecma_trim(deps.llm.run({ .task = llm::Task::plugin_llm, .prompt = std::string("[plugin:") + kAppId + "]\n" + prompt, .tools = {} })));
		if (body.empty()) body = "(提案の生成に失敗しました)";
		return http::json_reply(Json::object({ { "ok", true }, { "suggestion", deps.database.with([&](db::Database& db) { return save_suggestion(db, year, body); }) } }));
	} catch (const std::exception& error) {
		deps.log.warn(std::string("[furusato] suggest failed: ") + error.what());
		return refusal(error.what(), 502);
	}
}

Reply show_latest_suggestion(const GiftAppDeps& deps, const RequestContext& ctx) {
	const double year = http::number_query(ctx, "year", this_year());
	return http::json_reply(Json::object({ { "suggestion", deps.database.with([&](db::Database& db) { return latest_suggestion(db, year); }) } }));
}

}

http::Routes planning_routes(const GiftAppDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const GiftAppDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("GET", "/api/settings", [](const GiftAppDeps& own, const RequestContext&) { return settings_reply(own.database.with(load_settings)); }),
		route("POST", "/api/settings", [](const GiftAppDeps& own, const RequestContext& ctx) {
			const Json patch = settings_patch(read_body(ctx));
			return settings_reply(own.database.with([&](db::Database& db) { return save_settings(db, patch); }));
		}),
		route("POST", "/api/simulate", simulate),
		route("GET", "/api/summary", summarize_year),
		route("POST", "/api/suggest", suggest),
		route("GET", "/api/suggestions/latest", show_latest_suggestion),
	};
}

}
