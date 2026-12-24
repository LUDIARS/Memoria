// Domain: books
#include "books/single_flight.hpp"

namespace memoria::server::books {

using portus::Json;

std::optional<Json> SingleFlight::run_if_idle(const Work& work) {
	return run(work, false);
}

Json SingleFlight::run_or_join(const Work& work) {
	return run(work, true).value();
}

std::optional<Json> SingleFlight::run(const Work& work, bool waits) {
	std::packaged_task<Json()> task(work);
	std::shared_future<Json> result;
	bool is_mine = false;
	{
		const std::lock_guard lock(mutex_);
		is_mine = !running_.has_value();
		if (!is_mine && !waits) return std::nullopt;
		if (is_mine) running_ = task.get_future().share();
		result = *running_;
	}
	if (is_mine) {
		task();
		const std::lock_guard lock(mutex_);
		running_.reset();
	}
	return result.get();
}

}
