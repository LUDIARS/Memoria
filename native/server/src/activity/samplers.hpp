// Domain: activity-tracking
#pragma once
//アプリと Steam の控えを、決まった間隔で取る (server/lib/activity-sampler.ts)
#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include <portus/log.hpp>

#include "activity/foreground_app.hpp"
#include "db/shared_database.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::activity {

struct SamplerDeps {
	db::SharedDatabase& database;
	ForegroundReader read_foreground;
	//初めて見たアプリの分類を頼む
	std::function<void(const std::string& process_name, const std::vector<std::string>& window_titles)> classify;
	std::function<void()> sample_steam;
	std::function<void()> resolve_steam_names;		//裏で始めて、すぐ戻る
	portus::Logger log;
};

//Thread-safety: thread-safe。configure は動いている回を止めずに予定だけを入れ直す。stop は仕事の中から呼ばない
class Samplers {
public:
	explicit Samplers(SamplerDeps deps);

	//今の設定を読んで予定を入れ直す。入れてあるものは、すぐに 1 回取ってから間隔ごとに取る
	void configure();
	//最前面のアプリを 1 行入れる。interval_sec は、その行が表す秒数
	void sample_app(double interval_sec) const;
	//動いている回を待つ。App の停止の印を立ててから呼ぶ
	void stop();

private:
	const SamplerDeps deps_;
	std::atomic<int> app_seconds_{ 0 };		//いま入っている予定の間隔
	runtime::PeriodicTask app_;
	runtime::PeriodicTask steam_;
};

}
