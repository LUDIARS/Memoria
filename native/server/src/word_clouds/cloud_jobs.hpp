// Domain: word-clouds
#pragma once
//ワードクラウドを待ち行列で作る
#include <string>

#include "db/shared_database.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"

namespace memoria::server::word_clouds {

struct CloudDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
};

//もうある行の中身を作る。docs は材料の文書 (documents.hpp)
void enqueue_cloud(const CloudDeps& deps, double id, const std::string& docs, const std::string& label);

}
