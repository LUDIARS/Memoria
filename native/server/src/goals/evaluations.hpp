// Domain: task-management
#pragma once
//目標の達成の記録 (goal_eval_logs)。毎朝 7 時に、そのときの状態を 1 日 1 行ずつ残す (server/goals)
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::goals {

//タスクの一覧を読む口 (タスクの領域が入れる)
struct GoalSource {
	std::function<std::vector<portus::Json>()> goals;		//毎朝残すもの
	std::function<std::vector<portus::Json>()> everything;	//題名を引くため。目標でなくなったタスクも含む
};

//GET /api/goal-evals?month=2026-01。チェーンで読むのは、同じ path の POST
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, GoalSource source, chains::Ledger& ledger);

class DailyEvaluation {
public:
	DailyEvaluation(db::SharedDatabase& database, GoalSource source, portus::Logger log);

	void start();
	void stop() { task_.stop(); }

	//now が 7:00 台の最初の 1 分で、今日の分がまだなら残す
	void run_at(std::int64_t now_ms);

private:
	db::SharedDatabase& database_;
	const GoalSource source_;
	const portus::Logger log_;
	runtime::PeriodicTask task_;		//上のものを使うので最後に置く
};

}
