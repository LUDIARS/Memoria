// Domain: service-runtime
#pragma once
//待ち行列の順番を 1 つ取っておき、順番が来たら自分の糸で動かす。
//順番を待つ間に進められることがある仕事 (ディグの検索と下見など) が、待ち行列の見え方と順を変えずに使う
#include <functional>
#include <future>
#include <memory>

#include <portus/json.hpp>

#include "jobs/fifo_queue.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::jobs {

//Thread-safety: thread-compatible。作るのと動かすのは、別のスレッドでよい
class QueueTurn {
public:
	//作った時点で列に並ぶ。meta は FifoQueue::enqueue と同じ
	QueueTurn(FifoQueue& queue, portus::Json meta);
	//動かさないまま捨てれば、順番を譲る
	~QueueTurn();
	QueueTurn(const QueueTurn&) = delete;
	QueueTurn& operator=(const QueueTurn&) = delete;

	//順番が来るまで待って work を呼ぶ。1 度だけ。列は work が終わるまで次へ進まず、例外は列の履歴にも失敗として残る。
	//待つ間に stop が立つか、列が止まれば、順番を譲って runtime::Stopped
	void run(const runtime::StopFlag& stop, const std::function<void()>& work);

private:
	struct Shared;

	const std::shared_ptr<Shared> shared_;
	std::future<void> left_;		//列から抜けた
};

}
