// Domain: environment-sensing
#pragma once
//食事の写真の解析と、カロリーの推定を裏で動かす
#include <cstddef>
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "meals/photo_files.hpp"

namespace memoria::server::meals {

struct MealDeps {
	db::SharedDatabase& database;
	const PhotoFiles& photos;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
	portus::Logger log;
};

inline constexpr int kWholeMeal = -1;

//結果か失敗を行に書く
void enqueue_photo_analysis(const MealDeps& deps, double meal_id);

//addition_index は後から足した品の番号か kWholeMeal。その間に手で入れられた値は上書きしない。
//写真の無い食事は、終わりか失敗を ai_status に書く。品は、分からなければ何も書かない
void enqueue_calorie_estimate(const MealDeps& deps, double meal_id, int addition_index, const std::string& food_name);

//meal は食事の行。写真があれば解析、無ければ名前からの推定を積む
void enqueue_analysis(const MealDeps& deps, const portus::Json& meal);

//前に終わったときに途中だった解析と推定を積み直す
void enqueue_unanalyzed(const MealDeps& deps);

}
