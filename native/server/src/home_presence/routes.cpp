// Domain: home-presence-notice
#include "home_presence/routes.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include <lapilli/js_math.hpp>
#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "home_presence/place.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"

namespace memoria::server::home_presence {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kMsPerMinute = 60'000;
constexpr int kNotFound = 404;
constexpr int kConflict = 409;
constexpr const char* kNoDestination = "送り先がありません";
const chains::Operation kTest{ .number = 0x1069, .root = "presence-test", .timeout_ms = 160'000, .lane = "presence-test", .max_running = 4, .is_same_machine_only = true, .is_durable = true };

//画面で選べる分類。登録したものの控え
Json registered_categories(const settings::Values& values) {
	Json names = Json::array();
	try {
		const Json saved = Json::parse(values.text("task.categories.registered"));
		for (const Json& name : saved.items()) {
			if (name.is_string()) names.push_back(name);
		}
	} catch (const portus::JsonError&) {
		return Json::array();
	}
	return names;
}

Json choices(const settings::Values& values) {
	Json channels = Json::array();
	for (const char* channel : kDiscordChannels) channels.push_back(channel);
	Json messages = Json::object();
	for (const Event event : kEvents) messages.set(name_of(event), default_message(event));
	return Json::object({ { "categories", registered_categories(values) }, { "channels", std::move(channels) }, { "defaultMessages", std::move(messages) } });
}

Json status_view(db::Database& db, const settings::Values& values) {
	const std::optional<Home> home = find_home(db, values);
	const std::optional<Fix> fix = latest_fix(db);
	const std::optional<State> state = load_state(values);
	const auto age_minutes = [&] { return std::max(0.0, lapilli::js_math::js_round(static_cast<double>(portus::now_ms() - fix->recorded_at) / kMsPerMinute)); };
	return Json::object({
		{ "home", home ? Json::object({ { "source", home->source }, { "name", home->name }, { "radiusM", home->radius_m } }) : Json() },
		{ "zone", state ? Json(name_of(state->zone)) : Json() }, { "gpsAgeMin", fix ? Json(age_minutes()) : Json() },
	});
}

Reply show(db::Database& db) {
	const settings::Values values = settings::load(db);
	return http::json_reply(Json::object({
		{ "config", to_json(load_config(values)) }, { "rules", to_json(load_rules(values)) }, { "status", status_view(db, values) }, { "choices", choices(values) },
	}));
}

//config と rules のうち、書いてあるほうだけを置き換える
Reply update(db::Database& db, const Json& body) {
	const Json* rules = body.find("rules");
	const Json* written_config = body.find("config");
	//形の違うものを空として読むと、決まりを全部消してしまう
	if (rules && !rules->is_array()) return http::error_reply("rules must be an array", 400);
	if (written_config && !written_config->is_object()) return http::error_reply("config must be an object", 400);
	settings::Patch patch;
	if (written_config) {
		const Config config = config_from(*written_config);
		//切っていた間の古い状態と比べて知らせないように、入れたときは取り直す
		if (config.is_enabled && !load_config(settings::load(db)).is_enabled) patch[kStateKey] = "";
		patch[kConfigKey] = to_json(config).dump();
	}
	if (rules) patch[kRulesKey] = to_json(rules_from(*rules)).dump();
	settings::save(db, patch);
	const settings::Values values = settings::load(db);
	return http::json_reply(Json::object({ { "ok", true }, { "config", to_json(load_config(values)) }, { "rules", to_json(load_rules(values)) } }));
}

//見つからなければ nullopt
std::optional<Rule> find_rule(const NoticeDeps& deps, const std::string& id) {
	const std::vector<Rule> rules = load_rules(deps.database.with(settings::load));
	const auto rule = std::ranges::find(rules, id, &Rule::id);
	return rule == rules.end() ? std::nullopt : std::optional(*rule);
}

Json results_view(const Outcome& outcome) {
	Json results = Json::array();
	for (const SendResult& result : outcome.results) {
		results.push_back(Json::object({ { "kind", result.kind }, { "ok", result.is_ok }, { "reason", result.is_ok ? Json() : Json(result.reason) } }));
	}
	return results;
}

Reply send_test(const NoticeDeps& deps, const std::string& id) {
	const std::optional<Rule> rule = find_rule(deps, id);
	if (!rule) return http::json_reply(Json::object({ { "ok", false }, { "reason", "not_found" } }), kNotFound);
	if (rule->destinations.empty()) return http::json_reply(Json::object({ { "ok", false }, { "reason", kNoDestination } }), kConflict);
	const Outcome outcome = send_rule(deps, *rule, WhenEmpty::send, portus::now_ms());
	return http::json_reply(Json::object({ { "ok", outcome.is_sent() }, { "count", outcome.task_count }, { "results", results_view(outcome) } }), outcome.is_sent() ? 200 : kConflict);
}

chains::Order test_order(const NoticeDeps& deps, const std::string& id, chains::Ledger& ledger) {
	const std::optional<Rule> rule = find_rule(deps, id);
	if (!rule) throw chains::not_found("not_found");
	if (rule->destinations.empty()) throw chains::not_configured(kNoDestination);
	return { id, [&ledger, deps, rule = *rule](const chains::WorkPtr& work) {
		ledger.run_in_background(work, [deps, rule](chains::Step& step) {
			const Outcome outcome = send_rule(deps, rule, portus::now_ms(), step);
			return Json::object({ { "count", outcome.task_count }, { "results", results_view(outcome) } });
		});
	} };
}

}

http::Routes routes(NoticeDeps deps, const EnvLookup& env, chains::Ledger& ledger) {
	db::SharedDatabase& database = deps.database;
	return http::require_scope(http::Scope::admin, env, {
		portus::RouteDef("GET", "/api/home-presence", [&database](RequestContext&) { return database.with(show); }),
		portus::RouteDef("PUT", "/api/home-presence", [&database](RequestContext& ctx) {
			const Json body = http::read_json_object(ctx);
			return database.with([&](db::Database& db) { return update(db, body); });
		}),
		chains::with_chain({ "POST", "/api/home-presence/rules/{id}/test", [deps](RequestContext& ctx) { return send_test(deps, http::text_param(ctx, "id")); } }, kTest,
			[deps, &ledger](const RequestContext& ctx, const Json&) { return test_order(deps, http::text_param(ctx, "id"), ledger); }, ledger),
	});
}

}
