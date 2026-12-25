// Domain: task-management
#include "goals/evaluations.hpp"

#include <chrono>
#include <map>
#include <utility>

#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "chains/side_by_side.hpp"
#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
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
const chains::Operation kList{ .number = 0x1068, .root = "goal-evaluations", .timeout_ms = 20'000, .lane = "goal-evaluations", .max_running = 2, .is_same_machine_only = true, .is_read_only = true };

void save_evaluation(db::Database& db, const Json& goal, const std::string& date) {
	db::execute(db, R"sql(
		INSERT INTO goal_eval_logs (goal_id, date, status)
		VALUES (?, ?, ?)
		ON CONFLICT(goal_id, date) DO UPDATE SET
		  status = excluded.status,
		  evaluated_at = datetime('now'))sql",
		{ goal.at("id"), date, goal.at("status") });
}

using Titles = std::map<double, Json>;		//タスクの番号から、今の題名

Titles read_titles(const GoalSource& source) {
	Titles titles;
	for (const Json& task : source.everything()) titles.insert_or_assign(task.at("id").as_number(), task.at("title"));
	return titles;
}

Json read_records(db::SharedDatabase& database, const std::string& month) {
	return database.with([&](db::Database& db) {
		return db::select_all(db, R"sql(
			SELECT g.id, g.goal_id, g.date, g.status, g.evaluated_at,
			       NULL AS goal_title
			FROM goal_eval_logs g
			WHERE g.date LIKE ?
			ORDER BY g.goal_id, g.date)sql", { month + "%" });
	});
}

Json with_titles(const Json& records, const Titles& titles) {
	Json out = Json::array();
	for (Json row : records.items()) {
		if (const auto title = titles.find(row.at("goal_id").as_number()); title != titles.end()) row.set("goal_title", title->second);
		out.push_back(std::move(row));
	}
	return out;
}

std::string this_month() {
	return js::local_date(portus::now_ms()).substr(0, kMonthLength);
}

Reply list(db::SharedDatabase& database, const GoalSource& source, const RequestContext& ctx) {
	const std::string month = ctx.query_first("month").value_or(this_month());
	const Titles titles = read_titles(source);
	return http::json_reply(with_titles(read_records(database, month), titles));
}

//題名を引けなくても、記録は返す
Json list_in_units(db::SharedDatabase& database, const GoalSource& source, const std::string& month, chains::Step& step) {
	Json records;
	Titles titles;
	chains::side_by_side(2, 2, [&](std::size_t i) {
		if (i == 0) {
			step.run({ .name = "records", .failure = "storage-failed" }, [&](chains::Step& unit) {
				records = read_records(database, month);
				unit.result(Json::object({ { "count", records.items().size() } }));
			});
			return;
		}
		(void)step.attempt({ .name = "titles", .failure = "actio-unavailable" }, [&](chains::Step& unit) {
			titles = read_titles(source);
			unit.result(Json::object({ { "tasks", titles.size() } }));
		});
	});
	return Json::object({ { "items", with_titles(records, titles) } });
}

//全部の月は、封筒に入らない大きさになりうるので受けない
std::string wanted_month(const Json& params) {
	const Json& written = params.at("month");
	if (written.is_null()) return this_month();
	const std::string& month = written.as_string();
	const bool is_month = month.size() == kMonthLength && http::looks_like_date(month + "-01");
	if (!is_month) throw chains::invalid_argument("month must be YYYY-MM");
	return month;
}

}

http::Routes routes(db::SharedDatabase& database, GoalSource source, chains::Ledger& ledger) {
	return {
		portus::RouteDef("GET", "/api/goal-evals", [&database, source](RequestContext& ctx) { return list(database, source, ctx); }),
		chains::chain_only("/api/goal-evals", kList, [&database, &ledger, source](const RequestContext&, const Json& params) {
			return chains::Order{ "", [&database, &ledger, source, month = wanted_month(params)](const chains::WorkPtr& work) {
				ledger.run_in_background(work, [&database, source, month](chains::Step& step) { return list_in_units(database, source, month, step); });
			} };
		}, ledger),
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
