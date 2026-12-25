// Domain: llm-observatory
#pragma once
//CLI の記録を裏で読み、使用量を貯める (server/llm-usage/sync.ts)。頼まれたときだけ動く
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "llm/llm_config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm_usage {

struct SyncDeps {
	db::SharedDatabase& database;
	EnvLookup env;
	chains::Ledger& chains;
	std::function<llm::Config()> llm_config;		//手元の LLM の番地と、入っているモデルを調べるため
	runtime::StopFlag stop;
	portus::Logger log;
};

inline constexpr const char* kSyncLane = "llm-usage-sync";
inline constexpr const char* kOnlyTarget = "now";

//Thread-safety: thread-safe。読むのは一度に 1 本のスレッドだけ。stop はその中から呼ばない
class UsageSync {
public:
	explicit UsageSync(SyncDeps deps);
	~UsageSync();
	UsageSync(const UsageSync&) = delete;
	UsageSync& operator=(const UsageSync&) = delete;

	//動いていなければ始める。どちらでも、いまの様子を返す
	portus::Json start();
	//チェーンで頼まれた分を、裏で読む。もう動いていれば、その終わりを待って同じ結果にする
	void start(const chains::WorkPtr& work);
	[[nodiscard]] portus::Json status();

	//動いているものが終わるのを待つ (停止の印を先に立てる)
	void stop();

private:
	//始めてよければ、様子を「読んでいる」にして true。mutex_ を持って呼ぶ
	[[nodiscard]] bool begin();
	portus::Json run(chains::Step& step);
	[[nodiscard]] portus::Json wait_for_other(const chains::Step& step);
	portus::Json read_logs(chains::Step& step);
	void take_inventory(chains::Step& step);
	void set_progress(std::size_t current, std::size_t total);
	void finish(const char* state, const char* outcome_name, portus::Json outcome);

	SyncDeps deps_;
	std::mutex mutex_;		//status_ と worker_
	std::condition_variable is_finished_;
	portus::Json status_;
	std::thread worker_;
};

}
