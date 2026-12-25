// Domain: dev-throughput
#pragma once
//直近 30 日の開発量を集めて DB に書く。起動したときと 1 時間ごと、画面から頼まれたとき。同時に動くのは 1 つだけ
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "dev_throughput/counts.hpp"
#include "runtime/periodic_task.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::dev_throughput {

inline constexpr std::size_t kCollectedDays = 30;

struct CollectorDeps {
	db::SharedDatabase& database;
	chains::Ledger& chains;
	EnvLookup env;
	runtime::StopFlag stop;
	portus::Logger log;
	std::chrono::milliseconds search_gap{};		//GitHub の検索は 1 分に 30 回までなので、間を置く
};

//検索の間。ふだんは 2.5 秒で、MEMORIA_GITHUB_SEARCH_GAP_MS で変えられる (見比べの偽の相手のため)
[[nodiscard]] std::chrono::milliseconds search_gap(const EnvLookup& env);

inline constexpr const char* kCollectLane = "dev-throughput";
inline constexpr const char* kOnlyTarget = "now";

//Thread-safety: thread-safe。集めるのは一度に 1 つのスレッドだけ
class Collector {
public:
	explicit Collector(CollectorDeps deps);

	void start();
	void stop();

	//集め始める。もう動いていれば何もしない。終わりは待たない
	void request();
	//チェーンで頼まれた分を、裏で集める。もう動いていれば、その終わりを待つ
	void request(const chains::WorkPtr& work);
	//{ running, lastStartedAt, lastFinishedAt, lastError }
	[[nodiscard]] portus::Json status() const;

private:
	//始めてよければ、動いていることにして true
	[[nodiscard]] bool begin();
	//時計と今の口の分。失敗は様子に残すだけ
	void collect_quietly();
	//様子を書きながら集める。{ days, errors }
	portus::Json collect_and_finish(chains::Step& step);
	void finish(const std::string& error);
	[[nodiscard]] portus::Json wait_for_other(const chains::Step& step);
	//失敗の文を並べて返す。片方の相手が失敗しても、もう片方は書く
	[[nodiscard]] portus::Json collect(chains::Step& step);
	void collect_merges(const std::vector<std::string>& days, std::vector<std::string>& errors, chains::Step& unit);
	//数えた日の数。GitHub の上限に当たったら GithubRateLimitError
	[[nodiscard]] std::size_t collect_commits(const GithubSearch& search, const std::vector<std::string>& days, std::vector<std::string>& errors, chains::Step& unit);
	void collect_code_additions(const GithubSearch& search, const std::vector<std::string>& days, std::vector<std::string>& errors, chains::Step& github);

	struct Status {
		bool is_running = false;
		std::optional<std::string> started_at;
		std::optional<std::string> finished_at;
		std::optional<std::string> error;
	};

	const CollectorDeps deps_;
	std::optional<std::string> token_;		//最初に使うときに 1 度だけ探す。集める人だけが触る
	mutable std::mutex mutex_;
	std::condition_variable is_finished_;
	Status status_;
	runtime::PeriodicTask requested_;		//上のものを使うので最後に置く
	runtime::PeriodicTask hourly_;
};

}
