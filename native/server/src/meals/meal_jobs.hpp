// Domain: environment-sensing
#pragma once
//食事の写真の解析と、カロリーの推定を裏で動かす
#include <cstddef>
#include <string>
#include <utility>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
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
	chains::Ledger& chains;
	portus::Logger log;
};

//食事の仕事を数え、探す組。食事そのものを調べる仕事の対象は食事の番号で、品の推定は「結果を書く行」だけを知らせる
inline constexpr const char* kMealLane = "meal";

//LLM に聞くこと
struct Question {
	enum class Kind { none, photo, whole_meal, addition };

	Kind kind = Kind::none;
	double meal_id = 0;
	std::string food_name = {};			//whole_meal と addition
	std::size_t addition_index = 0;		//addition

	static Question none(double meal_id) { return { .kind = Kind::none, .meal_id = meal_id }; }
	static Question photo(double meal_id) { return { .kind = Kind::photo, .meal_id = meal_id }; }
	static Question whole_meal(double meal_id, std::string food_name) { return { .kind = Kind::whole_meal, .meal_id = meal_id, .food_name = std::move(food_name) }; }
	static Question addition(double meal_id, std::size_t index, std::string food_name) {
		return { .kind = Kind::addition, .meal_id = meal_id, .food_name = std::move(food_name), .addition_index = index };
	}
};

//meal は食事の行。写真があれば解析、無ければ名前からの推定
[[nodiscard]] Question question_about(const portus::Json& meal);

//裏で聞いて、結果か失敗を行に書く。待つ間に手で入れられた値は上書きしない。
//写真の無い食事は、終わりか失敗を ai_status に書く。品は、分からなければ何も書かない。none なら何もしない
void enqueue(const MealDeps& deps, const Question& question);

//同じことを step の下の単位として動かし、終わりまで待つ。列の順番は enqueue したものと同じように待つ。
//is_required なら、聞けなかったときに投げる。取り消されたら、行を「待っている」のまま残さない
enum class Failing { is_reported, stops_chain };
void ask_in_turn(const MealDeps& deps, const Question& question, Failing failing, chains::Step& step);

//前に終わったときに途中だった解析と推定を積み直す
void enqueue_unanalyzed(const MealDeps& deps);

//封筒に入れる食事の行。緯度と経度は文字列にする
[[nodiscard]] portus::Json meal_in_envelope(const portus::Json& meal);

}
