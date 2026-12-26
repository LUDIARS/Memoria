// Domain: ai-hub
#pragma once
//タスクを AI に任せる (server/agent-dispatch.ts)。CLI を裏で走らせて出力をファイルに残すか、Concordia に頼んで端末のタブで始めてもらうか、
//Concordia に委託して持ち主の承認を待つ (delegations.hpp)
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <lapilli/process.hpp>
#include <portus/json.hpp>
#include <portus/log.hpp>

#include "activity/events.hpp"
#include "agents/concordia_client.hpp"
#include "agents/delegations.hpp"
#include "agents/run_log.hpp"
#include "db/shared_database.hpp"
#include "llm/concordia_forward.hpp"
#include "runtime/live_process.hpp"

namespace memoria::server::agents {

struct RunDeps {
	db::SharedDatabase& database;
	std::filesystem::path data_dir;
	std::function<void(db::Database&, const activity::NewEvent&)> record;
	EnvLookup env;
	runtime::StopFlag stop;
	portus::Logger log;
	std::function<lapilli::process::EnvList()> environment = lapilli::process::current_environment;
	std::unique_ptr<DelegationApi> delegation = {};					//サービス間の接続が開いているときだけ
	std::chrono::milliseconds patience = std::chrono::minutes(30);		//裏で走らせるものは、これを過ぎたら止める
};

//Thread-safety: thread-safe。任せた仕事は別のスレッドで動く。stop は仕事の中から呼ばない
class Runs {
public:
	explicit Runs(RunDeps deps);
	~Runs();
	Runs(const Runs&) = delete;
	Runs& operator=(const Runs&) = delete;

	//始めて、そのときの記録の行を返す (終わるのは待たない)。agent は空なら project の既定、model は空なら agent の既定。
	//任せられない形なら std::runtime_error (文は利用者に見せる)
	//委託のときは、任せる相手を Concordia で選ぶので、agent と model は使わない
	portus::Json start(const portus::Json& task, const portus::Json& project, const std::string& agent, const std::string& model);

	//前の本体が追っていた Concordia への委託を、続きから追う。起動のときに 1 度だけ呼ぶ
	std::size_t resume();

	//裏で走らせているものを止め、委託したものは取り下げを頼む。どちらでもなければ理由を返す
	std::optional<std::string> cancel(std::int64_t run_id);
	[[nodiscard]] bool is_running(double run_id);

	//停止の印が立ったあとに呼ぶ。走っているものを止めて、終わるのを待つ
	void stop();

private:
	struct Job {
		std::int64_t id = 0;
		portus::Json task;
		portus::Json project;
		std::string agent;
		std::string model;
		std::string prompt;
		RunLog log;
	};
	struct Worker {
		bool is_local = true;			//Concordia に頼んだものは、頼み終わるまでの間だけここにある
		std::atomic<bool> is_cancelled{ false };
		std::atomic<bool> is_finished{ false };
		std::thread thread;
	};

	portus::Json start_local(std::shared_ptr<Job> job, const lapilli::process::EnvList& env);
	portus::Json start_in_concordia(std::shared_ptr<Job> job);
	void follow(Job& job, runtime::LiveProcess& process, const std::atomic<bool>& is_cancelled);
	struct Ending {
		std::optional<int> exit_code;		//最後まで動かなければ空
		bool is_cancelled = false;			//利用者が止めた
	};
	void finish(Job& job, const Ending& ending, std::chrono::steady_clock::time_point started);
	void ask_concordia(Job& job);

	//行を足して番号を振る
	void open(Job& job, const char* mode);
	void update(const Job& job, const portus::Json& patch);
	void note(const std::string& kind, const std::string& content, portus::Json metadata);
	void fail(Job& job, const std::string& log_line, const std::string& summary);
	void interrupt(Job& job);
	[[nodiscard]] portus::Json row_of(const Job& job);

	//終わったスレッドを片付け、まだ空きがあるかを見る。mutex_ を持って呼ぶ
	void require_room();
	void launch(std::int64_t id, bool is_local, std::function<void(const std::atomic<bool>&)> work);

	RunDeps deps_;
	ConcordiaClient concordia_;
	llm::ConcordiaForwarder forwarder_;
	const std::unique_ptr<Delegations> delegations_;		//委託の口が無ければ空
	std::mutex mutex_;
	std::map<std::int64_t, std::shared_ptr<Worker>> workers_;
};

}
