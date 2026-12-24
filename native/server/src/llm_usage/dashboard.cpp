// Domain: llm-observatory
#include "llm_usage/dashboard.hpp"

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "llm_usage/inventory.hpp"
#include "llm_usage/price.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr int kWeeklyLookbackDays = 104;
constexpr const char* kUnknownProject = "未判定";
constexpr const char* kInPeriod = "WHERE usage_date >= ? AND usage_date <= ?";

#define MEMORIA_TOTAL_TOKENS "(input_tokens + cache_read_tokens + cache_write_5m_tokens + cache_write_1h_tokens + cache_write_unknown_tokens + output_tokens)"

//料金の無い行の cost_usd は NULL。SUM は飛ばすので、別に数えて「まだ分からない」と見せる
const std::string kSummary = R"sql(
  COUNT(*) AS responses,
  COUNT(DISTINCT provider || ':' || session_id) AS sessions,
  COUNT(DISTINCT provider || ':' || family_id) AS families,
  COALESCE(SUM(input_tokens), 0) AS input_tokens,
  COALESCE(SUM(cache_read_tokens), 0) AS cache_read_tokens,
  COALESCE(SUM(cache_write_5m_tokens), 0) AS cache_write_5m_tokens,
  COALESCE(SUM(cache_write_1h_tokens), 0) AS cache_write_1h_tokens,
  COALESCE(SUM(cache_write_unknown_tokens), 0) AS cache_write_unknown_tokens,
  COALESCE(SUM(cache_write_5m_tokens + cache_write_1h_tokens + cache_write_unknown_tokens), 0) AS cache_write_tokens,
  COALESCE(SUM(output_tokens), 0) AS output_tokens,
  COALESCE(SUM()sql" MEMORIA_TOTAL_TOKENS R"sql(), 0) AS total_tokens,
  COALESCE(SUM(cost_usd), 0) AS cost_usd,
  COALESCE(SUM(cost_input_usd), 0) AS cost_input_usd,
  COALESCE(SUM(cost_cache_read_usd), 0) AS cost_cache_read_usd,
  COALESCE(SUM(cost_cache_write_usd), 0) AS cost_cache_write_usd,
  COALESCE(SUM(cost_output_usd), 0) AS cost_output_usd,
  COALESCE(SUM(CASE WHEN cost_usd IS NULL THEN 1 ELSE 0 END), 0) AS unpriced_responses,
  COALESCE(SUM(CASE WHEN cost_usd IS NULL THEN )sql" MEMORIA_TOTAL_TOKENS R"sql( ELSE 0 END), 0) AS unpriced_tokens,
  SUM(codex_credits) AS codex_credits,
  COALESCE(SUM(CASE WHEN provider = 'codex-cli' AND codex_credits IS NULL THEN 1 ELSE 0 END), 0) AS codex_uncredited_responses,
  MIN(usage_date) AS date_from, MAX(usage_date) AS date_to
)sql";

#undef MEMORIA_TOTAL_TOKENS

Json with_hit_rate(Json row) {
	const double cached = row.at("cache_read_tokens").as_number();
	const double everything = row.at("input_tokens").as_number() + cached + row.at("cache_write_tokens").as_number();
	row.set("contexts", row.at("responses"));
	row.set("cache_hit_rate", everything > 0 ? Json(cached / everything) : Json());
	return row;
}

class DashboardReader {
public:
	DashboardReader(db::Database& db, const Period& period) : db_(db), in_period_{ period.from, period.to } {}

	Json summary(const std::string& where, const std::vector<Json>& values) {
		return with_hit_rate(db::select_one(db_, ("SELECT " + kSummary + " FROM llm_usage_responses " + where).c_str(), values));
	}
	Json period_summary() { return summary(kInPeriod, in_period_); }
	Json daily() { return rows("SELECT usage_date AS date, " + kSummary + " FROM llm_usage_responses GROUP BY usage_date ORDER BY usage_date DESC LIMIT 90", {}); }

	Json by_model() { return grouped("provider, model, cost_basis", "GROUP BY provider, model, cost_basis ORDER BY cost_usd DESC, total_tokens DESC"); }
	Json by_effort() { return grouped("provider, effort", "GROUP BY provider, effort ORDER BY cost_usd DESC"); }
	Json by_project() {
		return grouped("project_key, MAX(project_name) AS project_name, GROUP_CONCAT(DISTINCT project_source) AS attribution_sources",
			"GROUP BY project_key ORDER BY cost_usd DESC, total_tokens DESC");
	}
	Json sessions();

private:
	Json rows(const std::string& sql, const std::vector<Json>& values) {
		Json out = Json::array();
		const Json found = db::select_all(db_, sql.c_str(), values);
		for (const Json& row : found.items()) out.push_back(with_hit_rate(row));
		return out;
	}
	Json grouped(const std::string& columns, const std::string& grouping) {
		return rows("SELECT " + columns + ", " + kSummary + " FROM llm_usage_responses " + kInPeriod + " " + grouping, in_period_);
	}
	std::map<std::pair<std::string, std::string>, Json> projects_by_family();

	db::Database& db_;
	std::vector<Json> in_period_;
};

//会話の一覧は 500 件までだが、合計は全部の返事から出す
std::map<std::pair<std::string, std::string>, Json> DashboardReader::projects_by_family() {
	const Json found = grouped("provider, family_id, project_key, MAX(project_name) AS project_name, GROUP_CONCAT(DISTINCT project_source) AS attribution_sources",
		"GROUP BY provider, family_id, project_key ORDER BY cost_usd DESC, project_key");
	std::map<std::pair<std::string, std::string>, Json> families;
	for (const Json& row : found.items()) families[{ row.at("provider").as_string(), row.at("family_id").as_string() }].push_back(row);
	return families;
}

//子エージェントの返事は、親の会話の行に入る
Json DashboardReader::sessions() {
	const auto projects = projects_by_family();
	Json out = grouped("provider, family_id AS session_id, MIN(occurred_at) AS started_at, MAX(occurred_at) AS ended_at, COUNT(DISTINCT agent_id) AS subagents, "
		"GROUP_CONCAT(DISTINCT model) AS models, GROUP_CONCAT(DISTINCT effort) AS efforts, GROUP_CONCAT(DISTINCT cost_basis) AS cost_basis",
		"GROUP BY provider, family_id ORDER BY ended_at DESC LIMIT 500");
	Json sessions = Json::array();
	for (const Json& row : out.items()) {
		const Json& own = projects.at({ row.at("provider").as_string(), row.at("session_id").as_string() });
		std::string names;
		for (const Json& project : own.items()) {
			const Json& name = project.at("project_name");
			names += (names.empty() ? "" : " / ") + (name.is_null() ? std::string(kUnknownProject) : name.as_string());
		}
		Json session = Json::object();
		for (const auto& [name, value] : row.members()) {
			if (name == "contexts") {
				session.set("projects", own);
				session.set("repo_name", names.empty() ? Json() : Json(names));
			}
			session.set(name, value);
		}
		sessions.push_back(std::move(session));
	}
	return sessions;
}

Json methodology(const EnvLookup& env) {
	return Json::object({
		{ "currency", "USD" },
		{ "cost_kind", "official_api_list_price_equivalent" },
		{ "not_billing", "Not an invoice, not subscription quota. Codex credits are a separate unit." },
		{ "price_version", kPriceVersion },
		{ "price_sources", Json::array({
			"https://platform.claude.com/docs/en/about-claude/pricing",
			"https://developers.openai.com/api/docs/pricing",
			"https://learn.chatgpt.com/docs/pricing",
		}) },
		{ "unpriced", "Models without an official price are counted in unpriced_* and excluded from cost_usd." },
		{ "cache_write_unknown", "Cache writes without a TTL breakdown are priced at the 5-minute rate (lower bound)." },
		{ "cache_hit_rate", "cache read / (uncached input + cache read + cache write)" },
		{ "contexts", "Unique provider responses (Claude message.id / Codex token_count increases)" },
		{ "initial_import_days", import_days(env) },
		{ "project_attribution", "Per-response declared project, otherwise Git repository; linked worktrees share their common repository. Unknown/legacy responses stay unassigned. No proportional guessing." },
	});
}

}

Json dashboard(db::Database& db, const Period& period, const EnvLookup& env, std::int64_t now_ms) {
	const std::string today = jst_date(now_ms);
	DashboardReader reader(db, period);
	Json summary = reader.period_summary();
	Json sessions = reader.sessions();
	const Json families = summary.at("families");
	const bool is_truncated = families.as_number() > static_cast<double>(sessions.items().size());
	return Json::object({
		{ "today", reader.summary("WHERE usage_date = ?", { today }) },
		{ "total", reader.summary("", {}) },
		{ "daily", reader.daily() },
		{ "weekly", weekly_trend(db, shift_date(today, -kWeeklyLookbackDays)) },
		{ "period", Json::object({
			{ "from", period.from }, { "to", period.to }, { "summary", std::move(summary) },
			{ "by_model", reader.by_model() }, { "by_effort", reader.by_effort() }, { "by_project", reader.by_project() },
			{ "sessions_total", families }, { "sessions_truncated", is_truncated },
		}) },
		{ "sessions", std::move(sessions) },
		{ "inventory", inventory_history(db) },
		{ "sources", db::select_one(db, R"sql(SELECT COUNT(*) AS total, SUM(CASE WHEN error IS NOT NULL THEN 1 ELSE 0 END) AS failed, MAX(imported_at) AS last_imported_at
    FROM llm_usage_sources)sql") },
		{ "legacy", db::select_one(db, "SELECT COUNT(*) AS records, MIN(usage_date) AS date_from, MAX(usage_date) AS date_to FROM llm_usage_records") },
		{ "methodology", methodology(env) },
	});
}

}
