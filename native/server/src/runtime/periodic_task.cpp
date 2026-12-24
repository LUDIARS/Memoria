// Domain: service-runtime
#include "runtime/periodic_task.hpp"

#include <exception>
#include <utility>

#include "runtime/stop.hpp"

namespace memoria::server::runtime {

PeriodicTask::PeriodicTask(std::string name, Work work, portus::Logger log) : name_(std::move(name)), work_(std::move(work)), log_(std::move(log)) {}

PeriodicTask::~PeriodicTask() {
	stop();
}

void PeriodicTask::schedule(Schedule plan) {
	{
		const std::lock_guard lock(mutex_);
		if (is_stopping_) return;
		next_ = Clock::now() + plan.first_delay;
		interval_ = plan.interval;
		if (!worker_.joinable()) worker_ = std::thread([this] { run_until_stopped(); });
	}
	changed_.notify_one();
}

void PeriodicTask::pause() {
	const std::lock_guard lock(mutex_);
	next_.reset();
}

void PeriodicTask::stop() {
	{
		const std::lock_guard lock(mutex_);
		is_stopping_ = true;
	}
	changed_.notify_one();
	if (worker_.joinable()) worker_.join();
}

void PeriodicTask::run_until_stopped() {
	std::unique_lock lock(mutex_);
	while (!is_stopping_) {
		if (!next_) {
			changed_.wait(lock);
			continue;
		}
		const Clock::time_point due = *next_;
		const Clock::time_point now = Clock::now();
		if (now < due) {
			changed_.wait_until(lock, due);
			continue;
		}
		//PC が眠っていた間や、仕事が長引いた間の回は、まとめて取り返さずに飛ばす
		if (interval_.count() > 0) next_ = due + interval_ > now ? due + interval_ : now + interval_;
		else next_.reset();
		lock.unlock();
		run_once();
		lock.lock();
	}
}

void PeriodicTask::run_once() const {
	try {
		work_();
	} catch (const Stopped&) {
		log_.debug(name_ + ": interrupted by shutdown");
	} catch (const std::exception& error) {
		log_.warn(name_ + " failed: " + error.what());
	}
}

}
