// Domain: daily-briefing
#pragma once
//おすすめの表 (recommendation_runs = 作った履歴、recommendation_not_useful = 参考にならないと言われたもの)
#include <cstdint>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::recommendations {

//いちばん新しい、作り終えた回。無ければ null
[[nodiscard]] portus::Json latest_done(db::Database& db);
[[nodiscard]] portus::Json find_run(db::Database& db, double id);
//新しい順。中身 (結果と LLM の記録) は含めない
[[nodiscard]] portus::Json list_runs(db::Database& db, double limit);
[[nodiscard]] bool has_running(db::Database& db);

//「作っている途中」の行を足し、その番号を返す
std::int64_t insert_run(db::Database& db);
struct Outcome {
	portus::Json items;			//おすすめの配列
	portus::Json log;			//LLM ごとの依頼の量と返事
	std::string agent_model;
	std::string synthesis_model;
};
//途中の回だけを、済みにする
void complete_run(db::Database& db, std::int64_t id, const Outcome& outcome);
//途中の回だけを失敗・取り消しにする。もう終わった回は変えない
void fail_run(db::Database& db, std::int64_t id, std::string_view error);
std::int64_t cancel_running(db::Database& db, std::string_view reason);
//途中のままの行を失敗にする。起動したときに、前の起動の残りへ使う
void fail_interrupted_runs(db::Database& db);

//参考にならないと言われたもの (新しい順)
[[nodiscard]] portus::Json list_not_useful(db::Database& db);

struct NotUseful {
	std::string title;
	std::string url;
	std::string reason;
};
//同じ URL なら書き直す。戻り値は入れた行
portus::Json save_not_useful(db::Database& db, const NotUseful& item);

}
