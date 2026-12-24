// Domain: spending-log
#include <exception>

#include <portus/util.hpp>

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

Reply sync(const RouteDeps& deps, const RequestContext& ctx) {
	const std::optional<Json> body = read_body(ctx);
	if (!body) return http::error_reply("invalid JSON body", 400);
	js::ShapeChecker check;
	const AskedRange asked = read_dates(check, js::Spot(*body));
	if (!check.passed()) return refusal(check);
	const auto resolved = resolve_range(asked, portus::now_ms());
	if (const auto* reason = std::get_if<std::string>(&resolved)) return http::error_reply(*reason, 400);
	const DateRange& range = std::get<DateRange>(resolved);
	const std::string base_url = deps.env("QUAESTOR_URL").value_or("");
	if (base_url.empty()) return http::error_reply("QUAESTOR_URL is not configured by Excubitor", 503);
	try {
		const Json exported = fetch_export(base_url, range, deps.stop);
		if (exported.at("date_from").as_string() != range.from || exported.at("date_to").as_string() != range.to) {
			return http::error_reply("Quaestor returned a different date range", 502);
		}
		return http::json_reply(deps.database.with([&](db::Database& db) { return save_export(db, exported, range); }));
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
		portus::RouteDef("POST", "/api/spending-logs/sync", [deps](RequestContext& ctx) { return sync(deps, ctx); }),
	};
}

}
