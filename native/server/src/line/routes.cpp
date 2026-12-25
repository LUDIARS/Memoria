// Domain: line-integration
#include "line/routes.hpp"

#include <exception>
#include <string>
#include <utility>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"

namespace memoria::server::line {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kConflict = 409;
constexpr int kBadGateway = 502;

Reply update(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	return database.with([&](db::Database& db) {
		if (const std::optional<std::string> problem = save_settings(db, body)) return http::json_reply(Json::object({ { "ok", false }, { "error", *problem }, { "reason", *problem } }), 400);
		Json out = Json::object({ { "ok", true } });
		const Json view = settings_view(load_settings(db));
		for (const auto& [key, value] : view.members()) out.set(key, value);
		return http::json_reply(out);
	});
}

const chains::Operation kTest{ .number = 0x1062, .root = "line-test", .timeout_ms = 12'000, .lane = "line-test", .is_same_machine_only = true, .is_durable = true };
constexpr const char* kTestText = "🔔 Memoria からのテスト送信です";

Json push_test(const Api& api, const Settings& settings, chains::Step& step) {
	step.run({ .name = "push", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) {
		PushResult result;
		try {
			result = push_text({ api.base, unit.stop() }, settings, kTestText);
		} catch (const std::exception&) {
			throw chains::Failure("line-unreachable", true, "LINE につながりませんでした", portus::UnitEffect::unknown);
		}
		if (!result.is_ok) throw chains::Failure("line-refused", false, result.reason);
	});
	return Json::object({ { "ok", true } });
}

chains::Order test_order(db::SharedDatabase& database, const Api& api, chains::Ledger& ledger) {
	Settings settings = database.with(load_settings);
	if (settings.token.empty() || settings.to.empty()) throw chains::conflict("LINE の鍵か送り先が未設定です");
	return { "now", [&ledger, api, settings = std::move(settings)](const chains::WorkPtr& work) {
		ledger.run_in_background(work, [api, settings](chains::Step& step) { return push_test(api, settings, step); });
	} };
}

Reply send_test(db::SharedDatabase& database, const Api& api) {
	const auto refused = [](const std::string& reason, int status) { return http::json_reply(Json::object({ { "ok", false }, { "error", reason }, { "reason", reason } }), status); };
	try {
		const PushResult result = push_text(api, database.with(load_settings), kTestText);
		return result.is_ok ? http::json_reply(Json::object({ { "ok", true }, { "reason", nullptr } })) : refused(result.reason, kConflict);
	} catch (const std::exception&) {
		return refused("LINE につながりませんでした", kBadGateway);		//例外の文には、送った先の番地が入りうる
	}
}

}

http::Routes routes(db::SharedDatabase& database, const EnvLookup& env, const Api& api, chains::Ledger& ledger) {
	return http::require_scope(http::Scope::admin, env, {
		portus::RouteDef("GET", "/api/line/settings", [&database](RequestContext&) { return http::json_reply(settings_view(database.with(load_settings))); }),
		portus::RouteDef("PUT", "/api/line/settings", [&database](RequestContext& ctx) { return update(database, ctx); }),
		chains::with_chain({ "POST", "/api/line/test", [&database, api](RequestContext&) { return send_test(database, api); } }, kTest,
			[&database, &ledger, api](const RequestContext&, const Json&) { return test_order(database, api, ledger); }, ledger),
	});
}

}
