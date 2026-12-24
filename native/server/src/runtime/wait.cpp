// Domain: service-runtime
#include "runtime/wait.hpp"

#include <algorithm>
#include <thread>

namespace memoria::server::runtime {

namespace {

constexpr std::chrono::milliseconds kCheckEvery{ 20 };

}

void wait_for(std::chrono::milliseconds time, const StopFlag& stop) {
	const auto deadline = std::chrono::steady_clock::now() + time;
	for (;;) {
		if (is_stopped(stop)) throw Stopped{};
		const auto left = deadline - std::chrono::steady_clock::now();
		if (left.count() <= 0) return;
		std::this_thread::sleep_for(std::min<std::chrono::steady_clock::duration>(left, kCheckEvery));
	}
}

}
