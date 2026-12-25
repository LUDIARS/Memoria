// Domain: activity-tracking
#pragma once
//初めて見たアプリの分類を待ち行列で行う (server/lib/queues.ts の maybeQueueApplication)
#include <optional>
#include <string>

#include "applications/classify.hpp"
#include "db/shared_database.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"

namespace memoria::server::applications {

struct ApplicationDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
};

//分類して行に書く。失敗も行に書いて、その文を返す
[[nodiscard]] std::optional<std::string> classify_and_save(const ApplicationDeps& deps, const Process& process);

//行がもうあるものと、名前が空のものは積まない
void enqueue_new_application(const ApplicationDeps& deps, Process process);
//前に終わったときに分類待ちだったものを、新しい順に積み直して、その数を返す。窓の題名は残っていないので、名前だけで分類する
std::size_t enqueue_pending_applications(const ApplicationDeps& deps);

}
