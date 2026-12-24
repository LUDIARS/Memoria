// Domain: spending-log
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "spending_log/analytics.hpp"
#include "spending_log/contract.hpp"
#include "spending_log/range_query.hpp"
#include "spending_log/routes.hpp"
#include "spending_log/stay_match.hpp"
#include "spending_log/store.hpp"

namespace memoria::server::spending_log {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

//期間のクエリを読み、その期間の記録で answer(db, 記録, 期間, 通貨の指定) を作る
template <class Answer>
Reply answer_range(db::SharedDatabase& database, const RequestContext& ctx, Answer answer) {
	const Json query = query_fields(ctx, { "date_from", "date_to", "currency" });
	js::ShapeChecker check;
	const AskedRange asked = read_range(check, js::Spot(query));
	if (!check.passed()) return refusal(check);
	const auto resolved = resolve_range(asked, portus::now_ms());
	if (const auto* reason = std::get_if<std::string>(&resolved)) return http::error_reply(*reason, 400);
	const DateRange& range = std::get<DateRange>(resolved);
	return http::json_reply(database.with([&](db::Database& db) {
		const Json records = list_records(db, { .date_from = range.from, .date_to = range.to });
		return answer(db, records, range, asked.currency);
	}));
}

Json stays_view(db::Database& db, const Json& records, const DateRange& range, const std::optional<std::string>&) {
	StayDays stays = match_stays(db, records);
	return Json::object({ { "privacy_class", kPrivacyClass }, { "retention_scope", kRetentionScope }, { "date_from", range.from }, { "date_to", range.to },
		{ "days", std::move(stays.days) }, { "count", stays.count } });
}

Json analytics_view(db::Database&, const Json& records, const DateRange& range, const std::optional<std::string>& asked_currency) {
	const std::vector<std::string> currencies = list_currencies(records);
	Json listed = Json::array();
	for (const std::string& currency : currencies) listed.push_back(currency);
	const std::string currency = asked_currency.value_or(currencies.empty() ? kDefaultCurrency : currencies.front());
	return Json::object({ { "privacy_class", kPrivacyClass }, { "retention_scope", kRetentionScope }, { "currencies", std::move(listed) }, { "analytics", analyze(records, currency, range) } });
}

}

http::Routes insight_routes(const RouteDeps& deps) {
	db::SharedDatabase& database = deps.database;
	return {
		portus::RouteDef("GET", "/api/spending-logs/stays", [&database](RequestContext& ctx) { return answer_range(database, ctx, stays_view); }),
		portus::RouteDef("GET", "/api/spending-logs/analytics", [&database](RequestContext& ctx) { return answer_range(database, ctx, analytics_view); }),
	};
}

}
