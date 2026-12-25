// Domain: activity-tracking
#pragma once
//初めて見たアプリの分類を待ち行列で行う (server/lib/queues.ts の maybeQueueApplication)
#include <string>

#include "applications/classify.hpp"
#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"

namespace memoria::server::applications {

struct ApplicationDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
	chains::Ledger& chains;
};

//同時に進める数を数える組。対象は、実行ファイルの名前。初めて見たアプリの自動の分類は、列が 1 つずつ進めるので数えない
inline constexpr const char* kApplicationLane = "application-classify";

//分類して行に書き、書いた行を返す。行が無ければ作る。できるまで待つ。失敗も行に書いてから投げ直す
[[nodiscard]] portus::Json classify_now(const ApplicationDeps& deps, const std::string& process_name);
//裏で分類する。{ application }
void start_classification(const ApplicationDeps& deps, const std::string& process_name, const chains::WorkPtr& work);

//行がもうあるものと、名前が空のものは積まない
void enqueue_new_application(const ApplicationDeps& deps, Process process);
//前に終わったときに分類待ちだったものを、新しい順に積み直して、その数を返す。窓の題名は残っていないので、名前だけで分類する
std::size_t enqueue_pending_applications(const ApplicationDeps& deps);

}
