// Domain: llm-observatory
#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "llm_usage/dashboard.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr std::size_t kMaxWeeks = 14;

struct Week {
	double cost_usd = 0;
	double tokens = 0;
	double contexts = 0;
	std::set<std::string> families;
};

}

std::string iso_week(const std::string& date) {
	namespace chrono = std::chrono;
	const std::optional<std::int64_t> midnight = js::parse_date(date + "T00:00:00Z");
	if (!midnight) return "NaN-WNaN";		//読めない日付の行も、Node 版と同じ 1 つの組にまとめる
	const chrono::sys_days day = chrono::floor<chrono::days>(chrono::sys_time<chrono::milliseconds>(chrono::milliseconds(*midnight)));
	const chrono::sys_days thursday = day + chrono::days(4 - static_cast<int>(chrono::weekday(day).iso_encoding()));
	const chrono::year year = chrono::year_month_day(thursday).year();
	const auto week = (thursday - chrono::sys_days(year / 1 / 1)).count() / 7 + 1;
	return std::to_string(static_cast<int>(year)) + (week < 10 ? "-W0" : "-W") + std::to_string(week);
}

Json weekly_trend(db::Database& db, const std::string& from_date) {
	const Json rows = db::select_all(db, R"sql(SELECT usage_date AS date, provider || ':' || family_id AS family,
      COUNT(*) AS contexts, SUM((input_tokens + cache_read_tokens + cache_write_5m_tokens
  + cache_write_1h_tokens + cache_write_unknown_tokens + output_tokens)) AS tokens, COALESCE(SUM(cost_usd), 0) AS cost_usd
    FROM llm_usage_responses WHERE usage_date >= ?
    GROUP BY usage_date, provider, family_id)sql", { from_date });
	std::map<std::string, Week, std::greater<>> weeks;
	for (const Json& row : rows.items()) {
		Week& week = weeks[iso_week(row.at("date").as_string())];
		week.cost_usd += row.at("cost_usd").as_number();
		week.tokens += row.at("tokens").as_number();
		week.contexts += row.at("contexts").as_number();
		week.families.insert(row.at("family").as_string());
	}
	Json out = Json::array();
	for (const auto& [name, week] : weeks) {
		if (out.items().size() == kMaxWeeks) break;
		out.push_back(Json::object({ { "week", name }, { "cost_usd", week.cost_usd }, { "tokens", week.tokens }, { "contexts", week.contexts }, { "sessions", week.families.size() } }));
	}
	return out;
}

}
