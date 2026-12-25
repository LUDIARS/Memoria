// Domain: task-management
#include "goals/evaluations.hpp"

#include <chrono>
#include <map>
#include <utility>

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "js/local_time.hpp"
#include "settings/store.hpp"

namespace memoria::server::goals {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kHour = 7;
constexpr int kRetryMinutes = 10;
constexpr const char* kLastDateKey = "goals.eval.last_date";
constexpr std::size_t kMonthLength = 7;		//"2026-01"

void save_evaluation(db::Database& db, const Json& goal, const std::string& date) {
	db::execute(db, R"sql(
		INSERT INTO goal_eval_logs (goal_id, date, status)
		VALUES (?, ?, ?)
		ON CONFLICT(goal_id, date) DO UPDATE SET
		  status = excluded.status,
		  evaluated_at = datetime('now'))sql",
		{ goal.at("id"), date, goal.at("status") });
}

Reply list(db::SharedDatabase& database, const GoalSource& source, const RequestContext& ctx) {
	const std::string month = ctx.query_first("month").value_or(js::local_date(portus::now_ms()).substr(0, kMonthLength));
	std::map<double, Json> titles;
	for (const Json& task : source.everything()) titles.insert_or_assign(task.at("id").as_number(), task.at("title"));
	const Json rows = database.with([&](db::Database& db) {
		return db::select_all(db, R"sql(
			SELECT g.id, g.goal_id, g.date, g.status, g.evaluated_at,
			       NULL AS goal_title
			FROM goal_eval_logs g
			WHERE g.date LIKE ?
			ORDER BY g.goal_id, g.date)sql", { month + "%" });
	});
	Json out = Json::array();
	for (Json row : rows.items()) {
		if (const auto title = titles.find(row.at("goal_id").as_number()); title != titles.end()) row.set("goal_title", title->second);
		out.push_back(std::move(row));
	}
	return http::json_reply(out);
}

}

http::Routes routes(db::SharedDatabase& database, GoalSource source) {
	return {
		portus::RouteDef("GET", "/api/goal-evals", [&database, source = std::move(source)](RequestContext& ctx) { return list(database, source, ctx); }),
	};
}

DailyEvaluation::DailyEvaluation(db::SharedDatabase& database, GoalSource source, portus::Logger log)
	: database_(database), source_(std::move(source)), log_(std::move(log)), task_("goals eval", [this] { run_at(portus::now_ms()); }, log_) {}

void DailyEvaluation::start() {
	task_.schedule({ .first_delay = std::chrono::minutes(1), .interval = std::chrono::minutes(1) });
}

void DailyEvaluation::run_at(std::int64_t now_ms) {
	const js::LocalTime now = js::local_time(now_ms);
	//Actio に届かなかった日は、済みの印が付かないので、次の分にやり直す
	if (now.hour != kHour || now.minute >= kRetryMinutes) return;
	const std::string today = js::local_date(now_ms);
	if (database_.with(settings::load).find(kLastDateKey) == today) return;

	const std::vector<Json> goals = source_.goals();
	database_.with([&](db::Database& db) {
		for (const Json& goal : goals) save_evaluation(db, goal, today);
		settings::save(db, { { kLastDateKey, today } });
	});
	log_.info("[goals eval] snapshotted " + std::to_string(goals.size()) + " goals for " + today);
}

}
