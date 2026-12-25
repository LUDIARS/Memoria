// Domain: feed-ingestion
#pragma once
//初めて開いたページの情報を、待ち行列で集める (server/lib/queues.ts の maybeQueuePageMetadata)
#include <string>

#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "net/patience.hpp"

namespace memoria::server::page_metadata {

struct PageDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
	net::CancelFlag cancel;
	portus::Logger log;
};

//行がもうあるもの、URL として読めないもの、この端末のページは積まない
void enqueue_new_page(const PageDeps& deps, const std::string& url);
//前に終わったときに取得待ちだったものを、新しい順に積み直して、その数を返す
std::size_t enqueue_pending_pages(const PageDeps& deps);

}
