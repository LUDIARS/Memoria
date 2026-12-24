// Domain: dev-throughput
#include "dev_throughput/routes.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

#include <portus/util.hpp>

#include "dev_throughput/jst_day.hpp"
#include "dev_throughput/store.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/utf8.hpp"

namespace memoria::server::dev_throughput {

using portus::Json;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxShownDays = 90;

//Number.parseInt(text, 10)。1 より小さいか、数で始まらなければ既定の日数
std::size_t shown_days(std::string_view text) {
	while (const std::size_t space = js::whitespace_at(text, 0)) text.remove_prefix(space);
	if (text.starts_with('+')) text.remove_prefix(1);
	std::size_t days = 0;
	for (; !text.empty() && text.front() >= '0' && text.front() <= '9'; text.remove_prefix(1)) {
		days = std::min(days * 10 + static_cast<std::size_t>(text.front() - '0'), kMaxShownDays);
	}
	return days > 0 ? days : kCollectedDays;
}

Json show(const Day& day) {
	return Json::object({ { "day", day.day }, { "rvMerged", day.merged }, { "rvByRepo", day.merged_by_repo }, { "commits", day.commits }, { "codeAdditions", day.code_additions } });
}

}

http::Routes routes(db::SharedDatabase& database, Collector& collector) {
	return {
		portus::RouteDef("GET", "/api/dev-throughput", [&database, &collector](RequestContext& ctx) {
			const std::vector<std::string> days = recent_jst_days(portus::now_ms(), shown_days(http::text_query(ctx, "days").value_or("")));
			Json shown = Json::array();
			for (const Day& day : database.with([&](db::Database& db) { return list_days(db, days); })) shown.push_back(show(day));
			return http::json_reply(Json::object({ { "days", std::move(shown) }, { "sync", collector.status() } }));
		}),
		portus::RouteDef("POST", "/api/dev-throughput/sync", [&collector](RequestContext&) {
			collector.request();
			return http::json_reply(collector.status(), 202);
		}),
	};
}

}
