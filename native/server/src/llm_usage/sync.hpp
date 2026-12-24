// Domain: llm-observatory
#pragma once
//CLI の記録を裏で読み、使用量を貯める (server/llm-usage/sync.ts)。頼まれたときだけ動く
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "llm/llm_config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm_usage {

struct SyncDeps {
	db::SharedDatabase& database;
	EnvLookup env;
	std::function<llm::Config()> llm_config;		//手元の LLM の番地と、入っているモデルを調べるため
	runtime::StopFlag stop;
	portus::Logger log;
};

//Thread-safety: thread-safe。読むのは中の 1 本のスレッド。stop はその中から呼ばない
class UsageSync {
public:
	explicit UsageSync(SyncDeps deps);
	~UsageSync();
	UsageSync(const UsageSync&) = delete;
	UsageSync& operator=(const UsageSync&) = delete;

	//動いていなければ始める。どちらでも、いまの様子を返す
	portus::Json start();
	[[nodiscard]] portus::Json status();

	//動いているものが終わるのを待つ (停止の印を先に立てる)
	void stop();

private:
	void run();
	portus::Json read_logs();
	void set_progress(std::size_t current, std::size_t total);
	void finish(const char* state, const char* outcome_name, portus::Json outcome);

	SyncDeps deps_;
	std::mutex mutex_;		//status_ と worker_
	portus::Json status_;
	std::thread worker_;
};

}
