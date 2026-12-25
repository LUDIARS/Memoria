// Domain: furusato-gifts
#include <algorithm>
#include <exception>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/fitting.hpp"
#include "chains/routes.hpp"
#include "furusato/limit_estimate.hpp"
#include "furusato/records.hpp"
#include "furusato/request_body.hpp"
#include "furusato/routes.hpp"
#include "furusato/schema.hpp"
#include "furusato/suggestion_prompt.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::furusato {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kSuggestLane = "furusato-suggest";

const chains::Operation kSuggest{ .number = 0x1850, .root = "furusato-suggest", .timeout_ms = 190'000, .lane = kSuggestLane, .is_same_machine_only = true, .is_durable = true };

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

double asked_year(const Json& body) {
	const Json written = rounded_or_null(body, "year");
	return written.is_number() ? written.as_number() : this_year();
}

//提案を書かせて残す。空の返事は、text_when_empty があればそれを残し、無ければ失敗にする
Json make_suggestion(const GiftAppDeps& deps, double year, const std::optional<std::string>& text_when_empty, chains::Step& step) {
	const chains::Part gathering{ .name = "material", .failure = "storage-failed" };
	const chains::Part composing{ .name = "compose", .failure = "llm-failed", .after = gathering.name, .effect = portus::UnitEffect::committed };
	step.plan(gathering);
	step.plan(composing);
	const SuggestionMaterial material = step.run(gathering, [&](chains::Step& unit) {
		SuggestionMaterial found = deps.database.with([&](db::Database& db) {
			const double limit = estimate_limit(load_settings(db)).at("limitYen").as_number();
			return SuggestionMaterial{ year, limit, donated_in(db, year), list_gifts(db, year), list_bookmarks(db, "watching") };
		});
		unit.result(Json::object({ { "limitYen", found.limit_yen }, { "donatedYen", found.donated_yen }, { "gifts", found.gifts.items().size() }, { "bookmarks", found.bookmarks.items().size() } }));
		return found;
	});
	return step.run(composing, [&](chains::Step& unit) {
		const std::string prompt = std::string("[plugin:") + kAppId + "]\n" + suggestion_prompt(material);
		std::string body(portus::ecma_trim(deps.llm.run({ .task = llm::Task::plugin_llm, .prompt = prompt, .tools = {}, .stop = unit.stop() })));
		if (body.empty() && !text_when_empty) throw chains::Failure("empty-answer", true, "LLM の返事が空でした");
		if (body.empty()) body = *text_when_empty;
		return deps.database.with([&](db::Database& db) { return save_suggestion(db, year, body); });
	});
}

Json suggestion_only(const Json& saved) {
	Json shown = saved;
	shown.set("body_md", chains::fitting_text(saved.at("body_md").as_string()));
	return Json::object({ { "suggestion", std::move(shown) } });
}

Reply suggest(const GiftAppDeps& deps, const RequestContext& ctx) {
	const double year = asked_year(read_body(ctx));
	try {
		Json saved;
		(void)deps.chains.run_here(kSuggestLane, js::to_string(year), [&](chains::Step& step) { return suggestion_only(saved = make_suggestion(deps, year, "(提案の生成に失敗しました)", step)); });
		return http::json_reply(Json::object({ { "ok", true }, { "suggestion", saved } }));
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
		chains::with_chain(route("POST", "/api/suggest", suggest), kSuggest, [deps](const RequestContext&, const Json& params) {
			const double year = asked_year(params);
			return chains::Order{ js::to_string(year), [deps, year](const chains::WorkPtr& work) {
				deps.chains.run_in_background(work, [deps, year](chains::Step& step) { return suggestion_only(make_suggestion(deps, year, std::nullopt, step)); });
			} };
		}, deps.chains),
		route("GET", "/api/suggestions/latest", show_latest_suggestion),
	};
}

}
