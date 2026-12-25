// Domain: concordia-integration
#include "blackbox/routes.hpp"

#include <algorithm>
#include <exception>
#include <optional>
#include <utility>

#include <lapilli/js_math.hpp>

#include "blackbox/condition.hpp"
#include "blackbox/decisions.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"

namespace memoria::server::blackbox {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kDefaultDecisions = 50;
constexpr double kMaxDecisions = 200;

Reply pending_decisions(db::SharedDatabase& database, const RequestContext& ctx) {
	const double limit = std::clamp(http::number_query_or(ctx, "limit", kDefaultDecisions), 1.0, kMaxDecisions);
	return http::json_reply(Json::object({ { "items", database.with([&](db::Database& db) { return list_pending(db, http::text_query(ctx, "domain"), limit); }) } }));
}

Reply give_verdict(Engine& engine, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!lapilli::js_math::js_is_integer(id)) return http::error_reply("invalid id", 400);
	const Json body = http::read_json_object(ctx);
	const std::string& verdict = body.at("verdict").as_string();
	if (verdict != "ok" && verdict != "ng") return http::error_reply("verdict must be 'ok' or 'ng'", 400);
	const Engine::VerdictResult result = engine.record_verdict(id, verdict == "ok");
	if (!result.is_found) return http::error_reply("decision not found", 404);
	if (result.is_conflicting) return http::error_reply("the opposite verdict is already given", 409);
	return http::json_reply(Json::object({ { "ok", true }, { "rule", result.updated_rule ? to_json(*result.updated_rule) : Json() } }));
}

Reply rules_of(db::SharedDatabase& database, const std::vector<std::string>& domains) {
	Json out = Json::array();
	for (const std::string& domain : domains) {
		for (const Rule& rule : database.with([&](db::Database& db) { return list_rules(db, domain); })) {
			Json view = to_json(rule);
			view.set("whenText", describe_condition(rule.when));
			out.push_back(std::move(view));
		}
	}
	return http::json_reply(Json::object({ { "rules", std::move(out) } }));
}

//{ "state": … } か、前の版の { "enabled": 真偽 }
std::optional<RuleState> asked_state(const Json& body) {
	if (const std::optional<RuleState> state = parse_rule_state(body.at("state").as_string())) return state;
	if (!body.at("enabled").is_bool()) return std::nullopt;
	return body.at("enabled").as_bool() ? RuleState::trial : RuleState::retired;
}

Reply change_state(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::optional<RuleState> state = asked_state(http::read_json_object(ctx));
	if (!state) return http::error_reply("state must be one of candidate,trial,auto,retired (or enabled:boolean)", 400);
	return database.with([&](db::Database& db) {
		std::optional<Rule> rule = find_rule(db, http::text_param(ctx, "id"));
		if (!rule) return http::error_reply("rule not found", 404);
		rule->state = *state;
		return http::json_reply(Json::object({ { "ok", true }, { "rule", to_json(save_rule(db, *rule)) } }));
	});
}

std::optional<double> number_only(const Json& value) {
	if (!value.is_number()) return std::nullopt;
	return value.as_number();
}

Reply add_rule(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string& domain = body.at("domain").as_string();
	if (domain.empty()) return http::error_reply("domain required", 400);
	if (!body.at("description").is_string()) return http::error_reply("description required", 400);
	RuleDraft draft{ .description = body.at("description").as_string(), .when = {}, .output = body.at("output"), .confidence = number_only(body.at("confidence")), .priority = number_only(body.at("priority")) };
	try {
		draft.when = checked_condition(body.find("when"));
	} catch (const std::exception& error) {
		return http::error_reply(std::string("invalid when: ") + error.what(), 400);
	}
	//人が書いたルールも、試しから始める
	const RuleState state = parse_rule_state(body.at("state").as_string()).value_or(RuleState::trial);
	const Rule rule = database.with([&](db::Database& db) { return insert_rule(db, domain, draft, state, "manual"); });
	return http::json_reply(Json::object({ { "ok", true }, { "rule", to_json(rule) } }));
}

}

http::Routes routes(db::SharedDatabase& database, Engine& engine, std::vector<std::string> domains) {
	return {
		RouteDef("GET", "/api/blackbox/decisions", [&database](RequestContext& ctx) { return pending_decisions(database, ctx); }),
		RouteDef("POST", "/api/blackbox/decisions/{id}/verdict", [&engine](RequestContext& ctx) { return give_verdict(engine, ctx); }),
		RouteDef("GET", "/api/blackbox/rules", [&database, domains = std::move(domains)](RequestContext& ctx) {
			const std::optional<std::string> domain = http::text_query(ctx, "domain");
			return rules_of(database, domain ? std::vector{ *domain } : domains);
		}),
		RouteDef("POST", "/api/blackbox/rules/{id}/toggle", [&database](RequestContext& ctx) { return change_state(database, ctx); }),
		RouteDef("POST", "/api/blackbox/rules", [&database](RequestContext& ctx) { return add_rule(database, ctx); }),
	};
}

}
