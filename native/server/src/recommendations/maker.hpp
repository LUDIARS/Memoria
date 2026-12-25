// Domain: daily-briefing
#pragma once
//おすすめを 1 回作る中身: 8 人のアナリストに同時に頼み、上位の LLM に 1 つへまとめさせて、行に書く
#include <cstdint>
#include <functional>

#include <portus/thread_pool.hpp>

#include "db/shared_database.hpp"
#include "llm/runner.hpp"
#include "recommendations/runs.hpp"

namespace memoria::server::recommendations {

struct MakerDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	std::function<llm::Config()> config;		//どのモデルで作ったかを残すため
};

//破棄は、動いている回が終わるのを待つ。Runs より先に破棄すること
class Maker {
public:
	explicit Maker(MakerDeps deps);

	//裏で作り始める (Runs::Launch)。やめさせた回が止まりきる前に重なりすぎたら、新しい回を失敗にする
	void launch(Runs& runs, std::int64_t id, const runtime::StopFlag& should_stop);

private:
	void make(Runs& runs, std::int64_t id, const runtime::StopFlag& should_stop);

	MakerDeps deps_;
	portus::ThreadPool workers_;
};

}
