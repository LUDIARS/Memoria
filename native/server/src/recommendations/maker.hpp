// Domain: daily-briefing
#pragma once
//おすすめを 1 回作る中身: 8 人のアナリストに同時に頼み、上位の LLM に 1 つへまとめさせて、行に書く
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

#include <portus/json.hpp>
#include <portus/thread_pool.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "llm/runner.hpp"
#include "recommendations/runs.hpp"

namespace memoria::server::recommendations {

//おすすめ作りを数え、探す組と、その中の「いま作っている回」。Discord への投稿も同じ組で、対象だけが違う
inline constexpr const char* kLane = "recommendation";
inline constexpr const char* kNewest = "now";
inline constexpr std::size_t kMaxRuns = 4;		//やめさせた回が止まりきる前に、次の回と重なる

struct MakerDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	std::function<llm::Config()> config;		//どのモデルで作ったかを残すため
	chains::Ledger& chains;
	Runs& runs;
};

//破棄は、動いている回が終わるのを待つ。Runs より先に破棄すること
class Maker {
public:
	explicit Maker(MakerDeps deps);

	//今の口: 裏で作り始めて、すぐ戻る。もう作っている途中なら偽。replace なら、途中のものを取り消して始める
	[[nodiscard]] bool start(bool replace);
	//チェーン: work として作る。もう作っている途中なら busy で失敗する。data は { run_id, result_count }
	void start(bool replace, const chains::WorkPtr& work);

	//作り直して、おすすめの配列を返す。途中のものは取り消す。数分かかるので、DB の鍵を持ったまま呼ばない。
	//失敗と、ほかの頼みに替わったときは std::exception、停止と取り消しは runtime::Stopped
	[[nodiscard]] portus::Json make_now();
	//同じことを、step の下の単位として進める
	[[nodiscard]] portus::Json make_now(chains::Step& step);

private:
	void launch(std::int64_t id, const chains::WorkPtr& work);
	portus::Json make(std::int64_t id, chains::Step& step);
	portus::Json make_in_units(std::int64_t id, chains::Step& step);

	MakerDeps deps_;
	portus::ThreadPool workers_;
};

}
