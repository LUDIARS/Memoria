// Domain: spending-log
#include <exception>

#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "spending_log/advice.hpp"
#include "spending_log/analytics.hpp"
#include "spending_log/local_llm.hpp"
#include "spending_log/range_query.hpp"
#include "spending_log/relay_consent.hpp"
#include "spending_log/routes.hpp"
#include "spending_log/store.hpp"

namespace memoria::server::spending_log {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kAdviceLane = "spending-advice";
constexpr const char* kAdviceTarget = "";		//期間が違えば別のものなので、相乗りしない

const chains::Operation kMakeAdvice{ .number = 0x1849, .root = "spending-advice", .timeout_ms = 190'000, .lane = kAdviceLane, .is_same_machine_only = true, .is_durable = true };

AdviceSettingsPatch read_patch(js::ShapeChecker& check, const js::Spot& at) {
	if (!check.object(at)) return {};
	const auto text = [&](const char* name) {
		const js::Spot here = at.key(name);
		return here.value() ? std::optional(check.text(here, { .min = 1 }).as_string()) : std::nullopt;
	};
	AdviceSettingsPatch patch;
	if (const js::Spot consent = at.key("consent"); consent.value()) patch.consent = check.boolean(consent).as_bool();
	patch.base_url = text("base_url");
	patch.model = text("model");
	return patch;
}

Reply change_settings(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::optional<Json> body = read_body(ctx);
	if (!body) return http::error_reply("invalid JSON body", 400);
	js::ShapeChecker check;
	const AdviceSettingsPatch patch = read_patch(check, js::Spot(*body));
	if (!check.passed()) return refusal(check);
	if (patch.base_url) {
		try {
			require_local_llm_url(*patch.base_url);
		} catch (const std::exception& error) {
			return http::error_reply(error.what(), 400);
		}
	}
	return database.with([&](db::Database& db) {
		write_advice_settings(db, patch);
		const AdviceSettings settings = read_advice_settings(db);
		const std::int64_t updated = patch.consent ? apply_consent(db, settings.has_consent) : 0;
		return http::json_reply(Json::object({ { "ok", true }, { "settings", settings_view(settings) }, { "relay_scope_updated", updated } }));
	});
}

std::string main_currency(db::Database& db, const DateRange& range) {
	const std::vector<std::string> currencies = list_currencies(list_records(db, { .date_from = range.from, .date_to = range.to }));
	return currencies.empty() ? kDefaultCurrency : currencies.front();
}

//形が違えば chains::Refusal
AdviceRequest read_request(db::SharedDatabase& database, const Json& body) {
	js::ShapeChecker check;
	const AskedRange asked = read_range(check, js::Spot(body));
	if (!check.passed()) throw chains::invalid_argument(check.message());
	const auto resolved = resolve_range(asked, portus::now_ms());
	if (const auto* reason = std::get_if<std::string>(&resolved)) throw chains::invalid_argument(*reason);
	const DateRange& range = std::get<DateRange>(resolved);
	return { range, asked.currency ? *asked.currency : database.with([&](db::Database& db) { return main_currency(db, range); }) };
}

//チェーンの答え。集計と助言の文は金額や店の名前を含むので、チェーンの記録には残さない。助言の一覧で読む
Json shown_report(const Json& report) {
	Json shown = Json::object();
	for (const auto& [name, value] : report.members()) if (name != "analytics" && name != "advice_markdown") shown.set(name, value);
	return Json::object({ { "report", std::move(shown) } });
}

Reply create_advice(const RouteDeps& deps, const RequestContext& ctx) {
	const std::optional<Json> body = read_body(ctx);
	if (!body) return http::error_reply("invalid JSON body", 400);
	std::optional<AdviceRequest> request;
	try {
		request = read_request(deps.database, *body);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
	try {
		Json report;
		(void)deps.chains.run_here(kAdviceLane, kAdviceTarget, [&](chains::Step& step) { return shown_report(report = make_advice(deps.database, *request, step)); });
		return http::json_reply(Json::object({ { "ok", true }, { "report", report } }));
	} catch (const NoConsent& error) {
		return http::error_reply(error.what(), 403);
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 502);
	}
}

}

http::Routes advice_routes(const RouteDeps& deps) {
	db::SharedDatabase& database = deps.database;
	return {
		portus::RouteDef("GET", "/api/spending-logs/advice/settings", [&database](RequestContext&) {
			return database.with([](db::Database& db) { return http::json_reply(Json::object({ { "settings", settings_view(read_advice_settings(db)) } })); });
		}),
		portus::RouteDef("PUT", "/api/spending-logs/advice/settings", [&database](RequestContext& ctx) { return change_settings(database, ctx); }),
		portus::RouteDef("GET", "/api/spending-logs/advice", [&database](RequestContext&) {
			return database.with([](db::Database& db) {
				return http::json_reply(Json::object({ { "settings", settings_view(read_advice_settings(db)) }, { "reports", list_advice(db) } }));
			});
		}),
		chains::with_chain(portus::RouteDef("POST", "/api/spending-logs/advice", [deps](RequestContext& ctx) { return create_advice(deps, ctx); }), kMakeAdvice, [deps](const RequestContext&, const Json& params) {
			return chains::Order{ "", [deps, request = read_request(deps.database, params)](const chains::WorkPtr& work) {
				deps.chains.run_in_background(work, [&database = deps.database, request](chains::Step& step) { return shown_report(make_advice(database, request, step)); });
			} };
		}, deps.chains),
	};
}

}
