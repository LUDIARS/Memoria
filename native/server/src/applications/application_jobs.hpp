#pragma once
//初めて見たアプリの分類を待ち行列で行う (server/lib/queues.ts の maybeQueueApplication)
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

//行がもうあるものと、名前が空のものは積まない
void enqueue_new_application(const ApplicationDeps& deps, Process process);

}
