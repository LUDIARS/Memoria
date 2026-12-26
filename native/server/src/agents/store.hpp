// Domain: ai-hub
#pragma once
//作業を任せる先のプロジェクト (agent_projects) と、任せた 1 回ごとの記録 (agent_runs)
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::agents {

[[nodiscard]] portus::Json list_projects(db::Database& db);
//無ければ null
[[nodiscard]] portus::Json find_project(db::Database& db, double id);
//rules は文字列か null
std::int64_t add_project(db::Database& db, const std::string& name, const std::string& path, const portus::Json& rules, const std::string& default_agent);
//patch のキーは name・path・rules・default_agent だけ。空なら何もしない
void update_project(db::Database& db, double id, const portus::Json& patch);
void remove_project(db::Database& db, double id);

struct RunFilter {
	std::optional<double> task_id;
	std::optional<double> project_id;
	double limit = 100;
};
[[nodiscard]] portus::Json list_runs(db::Database& db, const RunFilter& filter);
[[nodiscard]] portus::Json find_run(db::Database& db, double id);
std::int64_t add_run(db::Database& db, const portus::Json& row);
//Concordia への委託のうち、まだ終わっていないもの
[[nodiscard]] portus::Json unfinished_delegations(db::Database& db);
//前の本体が見届けないまま終わったものを、失敗にする (Concordia への委託は、続きから追うので触らない)。直した数を返す。始めたばかりのものを巻き込まないよう、起動のときにだけ呼ぶ
std::size_t settle_interrupted_runs(db::Database& db, const std::string& finished_at);
//patch のキーは agent_runs の列の名前
void update_run(db::Database& db, std::int64_t id, const portus::Json& patch);

}
