// Domain: memo-and-diary
#pragma once
//ブックマークの要約を待ち行列で作る (server/lib/queues.ts の enqueueSummary)
#include <cstddef>
#include <functional>
#include <string>

#include "bookmarks/html_files.hpp"
#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"

namespace memoria::server::bookmarks {

struct SummaryDeps {
	db::SharedDatabase& database;
	const HtmlFiles& files;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
	chains::Ledger& chains;
	std::function<void(const std::string& title)> on_done = {};		//要約が済んで行に書いた後に呼ぶ
};

//同時に進める数を数える組。対象は、ブックマークの番号
inline constexpr const char* kSummaryLane = "bookmark-summary";

void enqueue_summary(const SummaryDeps& deps, double bookmark_id);
void enqueue_summary(const SummaryDeps& deps, double bookmark_id, const chains::WorkPtr& work);

//前に終わったときに残った分を積み直して、その数を返す。保存したら要約する設定を切ってあれば、頼まなかったことにする
std::size_t enqueue_pending_summaries(const SummaryDeps& deps);

}
