// Domain: spending-log
#include <exception>

#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "js/date_parse.hpp"
#include "spending_log/contract.hpp"
#include "spending_log/quaestor_client.hpp"
#include "spending_log/range_query.hpp"
#include "spending_log/relay_consent.hpp"
#include "spending_log/routes.hpp"
#include "spending_log/store.hpp"

namespace memoria::server::spending_log {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kSyncLane = "spending-sync";

const chains::Operation kSync{ .number = 0x1848, .root = "spending-sync", .timeout_ms = 30'000, .lane = kSyncLane, .is_same_machine_only = true, .is_durable = true };

Reply list_all(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json query = query_fields(ctx, { "date_from", "date_to", "source_kind" });
	const js::Spot at(query);
	js::ShapeChecker check;
	const AskedRange asked = read_dates(check, at);
	std::optional<std::string> source_kind;
	if (const js::Spot kind = at.key("source_kind"); kind.value()) source_kind = check.choice(kind, { "receipt", "transaction" }).as_string();
	if (!check.passed()) return refusal(check);
	if (asked.from && asked.to && *asked.from > *asked.to) return http::error_reply("date_from must be on or before date_to", 400);
	return database.with([&](db::Database& db) {
		const Json records = list_records(db, { .date_from = asked.from, .date_to = asked.to, .source_kind = source_kind });
		return http::json_reply(Json::object({
			{ "privacy_class", kPrivacyClass }, { "retention_scope", kRetentionScope }, { "llm_relay_scope", relay_scope(read_advice_settings(db).has_consent) },
			{ "records", records }, { "count", records.items().size() }, { "daily_summaries", summarize_days(records) },
		}));
	});
}

Json save_export(db::Database& db, const Json& exported, const DateRange& range) {
	const bool has_consent = read_advice_settings(db).has_consent;
	const Replaced replaced = replace_range(db, exported, js::iso_string(static_cast<double>(portus::now_ms())), has_consent);
	const Json records = list_records(db, { .date_from = range.from, .date_to = range.to });
	return Json::object({
		{ "ok", true }, { "privacy_class", exported.at("privacy_class") }, { "retention_scope", exported.at("retention_scope") }, { "llm_relay_scope", relay_scope(has_consent) },
		{ "date_from", range.from }, { "date_to", range.to }, { "inserted_or_updated", replaced.written }, { "removed", replaced.removed },
		{ "daily_summaries", summarize_days(records) },
	});
}

struct SyncRequest {
	std::string base_url;
	DateRange range;
};

//形が違うか、相手が決まっていなければ chains::Refusal
SyncRequest read_request(const RouteDeps& deps, const Json& body) {
	js::ShapeChecker check;
	const AskedRange asked = read_dates(check, js::Spot(body));
	if (!check.passed()) throw chains::invalid_argument(check.message());
	const auto resolved = resolve_range(asked, portus::now_ms());
	if (const auto* reason = std::get_if<std::string>(&resolved)) throw chains::invalid_argument(*reason);
	const std::string base_url = deps.env("QUAESTOR_URL").value_or("");
	if (base_url.empty()) throw chains::Refusal(503, chains::not_configured("").code(), "QUAESTOR_URL is not configured by Excubitor");
	return { base_url, std::get<DateRange>(resolved) };
}

Json sync_range(db::SharedDatabase& database, const SyncRequest& request, chains::Step& step) {
	const chains::Part exporting{ .name = "export", .failure = "quaestor-unavailable" };
	const chains::Part replacing{ .name = "replace", .failure = "storage-failed", .after = exporting.name, .effect = portus::UnitEffect::committed };
	step.plan(exporting);
	step.plan(replacing);
	const DateRange& range = request.range;
	const Json exported = step.run(exporting, [&](chains::Step& unit) {
		Json found = fetch_export(request.base_url, range, unit.stop());
		if (found.at("date_from").as_string() != range.from || found.at("date_to").as_string() != range.to) throw chains::Failure("range-mismatch", false, "Quaestor returned a different date range");
		unit.result(Json::object({ { "records", found.at("records").items().size() } }));
		return found;
	});
	return step.run(replacing, [&](chains::Step& unit) {
		Json saved = database.with([&](db::Database& db) { return save_export(db, exported, range); });
		unit.result(Json::object({ { "inserted_or_updated", saved.at("inserted_or_updated") }, { "removed", saved.at("removed") } }));
		return saved;
	});
}

//チェーンの答え。日ごとのまとめは長く、小数も入るので、記録の一覧で読む
Json without_days(const Json& saved) {
	Json out = Json::object();
	for (const auto& [name, value] : saved.members()) if (name != "daily_summaries") out.set(name, value);
	return out;
}

Reply sync(const RouteDeps& deps, const RequestContext& ctx) {
	const std::optional<Json> body = read_body(ctx);
	if (!body) return http::error_reply("invalid JSON body", 400);
	try {
		const SyncRequest request = read_request(deps, *body);
		Json saved;
		(void)deps.chains.run_here(kSyncLane, "", [&](chains::Step& step) { return without_days(saved = sync_range(deps.database, request, step)); });
		return http::json_reply(saved);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 502);
	}
}

}

http::Routes sync_routes(const RouteDeps& deps) {
	return {
		portus::RouteDef("GET", "/api/spending-logs", [&database = deps.database](RequestContext& ctx) { return list_all(database, ctx); }),
		chains::with_chain(portus::RouteDef("POST", "/api/spending-logs/sync", [deps](RequestContext& ctx) { return sync(deps, ctx); }), kSync, [deps](const RequestContext&, const Json& params) {
			return chains::Order{ "", [deps, request = read_request(deps, params)](const chains::WorkPtr& work) {
				deps.chains.run_in_background(work, [&database = deps.database, request](chains::Step& step) { return without_days(sync_range(database, request, step)); });
			} };
		}, deps.chains),
	};
}

}
