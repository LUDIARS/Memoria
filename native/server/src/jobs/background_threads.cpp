// Domain: service-runtime
#include "jobs/background_threads.hpp"

#include <exception>
#include <iterator>
#include <string>

#include "runtime/stop.hpp"

namespace memoria::server::jobs {

void BackgroundThreads::start(std::function<void()> job) {
	std::list<Running> finished;
	{
		const std::lock_guard lock(mutex_);
		if (is_joining_) return;
		for (auto it = running_.begin(); it != running_.end();) {
			const auto next = std::next(it);
			if (it->is_done) finished.splice(finished.end(), running_, it);
			it = next;
		}
		Running& self = running_.emplace_back();
		self.thread = std::thread([this, job = std::move(job), &self] { run(job, self); });
	}
	for (Running& done : finished) done.thread.join();		//印を立てた後は、片付けるだけなので待たされない
}

void BackgroundThreads::run(const std::function<void()>& job, Running& self) {
	try {
		job();
	} catch (const std::exception& error) {
		log_.error(std::string("[background] ") + error.what());
	} catch (const runtime::Stopped&) {
		//本体が終わるか、頼んだ人が取り消した
	}
	const std::lock_guard lock(mutex_);
	self.is_done = true;
}

void BackgroundThreads::join() {
	{
		const std::lock_guard lock(mutex_);
		is_joining_ = true;
	}
	//このあとは誰も足さないので、鍵の外で待てる
	for (Running& running : running_) {
		if (running.thread.joinable()) running.thread.join();
	}
	running_.clear();
}

}
