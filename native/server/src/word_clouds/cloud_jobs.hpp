// Domain: word-clouds
#pragma once
//ワードクラウドを待ち行列で作る
#include <cstddef>
#include <string>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"

namespace memoria::server::word_clouds {

struct CloudDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	chains::Ledger& chains;
	jobs::FifoQueue& queue;
};

//もうある行の、作る中身。docs は材料の文書 (documents.hpp)
struct CloudOrder {
	double id = 0;
	std::string label;
	std::string docs;
	std::size_t documents = 0;		//文書の数
};

inline constexpr const char* kCloudLane = "word-cloud";

void start_cloud(const CloudDeps& deps, CloudOrder order, const chains::WorkPtr& work);

}
