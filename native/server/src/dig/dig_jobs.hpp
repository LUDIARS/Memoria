// Domain: feed-ingestion
#pragma once
//ディグを裏で動かす。速い順に 3 つを走らせ、済んだものから行に書く (画面はそれを順に見せる)
//  1. 検索結果のページを読む (LLM なし。待ち行列の外)
//  2. 下見: 検索結果の一覧だけを LLM に返させる (3 と並べて動かす)
//  3. 本調査: ページを読ませて、要約と出典を作る。これが済むまで次のディグは始まらない
#include <functional>
#include <optional>
#include <string>

#include <portus/log.hpp>
#include <portus/thread_pool.hpp>

#include "db/shared_database.hpp"
#include "dig/web_search.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "push/notice.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::dig {

struct DigDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
	SearchSites sites;
	runtime::StopFlag stop;
	portus::Logger log;
	push::Notify notify;
};

//破棄する前に、待ち行列を止めておくこと (積んだ仕事がこれを使う)
class DigJobs {
public:
	explicit DigJobs(DigDeps deps);

	void enqueue(double id, const std::string& query, const std::string& engine, const std::optional<std::string>& theme);

private:
	void research(double id, const std::string& query, const std::string& engine, const std::optional<std::string>& theme);
	//失敗しても記録だけ残す。what は記録に出す名前
	void run_beside(portus::ThreadPool& workers, double id, const char* what, std::function<void()> work);

	DigDeps deps_;
	portus::ThreadPool searches_;		//この 2 つは最後に置く (破棄のときに、動いている仕事が終わるのを待つ)
	portus::ThreadPool previews_;
};

}
