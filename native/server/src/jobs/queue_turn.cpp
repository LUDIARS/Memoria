// Domain: service-runtime
#include "jobs/queue_turn.hpp"

#include <chrono>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <utility>

namespace memoria::server::jobs {

namespace {

constexpr std::chrono::milliseconds kStopCheck{ 50 };

}

struct QueueTurn::Shared {
	std::mutex mutex;
	std::condition_variable changed;
	bool has_come = false;
	bool is_over = false;			//動かし終えたか、譲った
	std::exception_ptr problem;

	//列の糸で動く。順番が来たことを知らせ、終わるまで列を止めておく
	void hold() {
		std::unique_lock lock(mutex);
		if (is_over) return;
		has_come = true;
		changed.notify_all();
		changed.wait(lock, [this] { return is_over; });
		if (problem) std::rethrow_exception(problem);
	}

	void finish(std::exception_ptr error) {
		{
			const std::lock_guard lock(mutex);
			is_over = true;
			problem = std::move(error);
		}
		changed.notify_all();
	}
};

QueueTurn::QueueTurn(FifoQueue& queue, portus::Json meta) : shared_(std::make_shared<Shared>()), left_(queue.enqueue(std::move(meta), [shared = shared_] { shared->hold(); })) {}

QueueTurn::~QueueTurn() {
	const std::lock_guard lock(shared_->mutex);
	shared_->is_over = true;
	shared_->changed.notify_all();
}

void QueueTurn::run(const runtime::StopFlag& stop, const std::function<void()>& work) {
	{
		std::unique_lock lock(shared_->mutex);
		while (!shared_->has_come) {
			const bool has_left = left_.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
			if (has_left || runtime::is_stopped(stop)) {
				shared_->is_over = true;
				throw runtime::Stopped{};
			}
			shared_->changed.wait_for(lock, kStopCheck);
		}
	}
	try {
		work();
	} catch (const std::exception&) {
		shared_->finish(std::current_exception());
		throw;
	} catch (const runtime::Stopped&) {
		shared_->finish(std::current_exception());
		throw;
	}
	shared_->finish(nullptr);
}

}
