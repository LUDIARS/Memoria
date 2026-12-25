// Domain: service-runtime
#include "chains/side_by_side.hpp"

#include <algorithm>
#include <atomic>
#include <future>
#include <vector>

namespace memoria::server::chains {

void side_by_side(std::size_t count, std::size_t at_once, const std::function<void(std::size_t)>& fn) {
	if (at_once <= 1) {
		for (std::size_t i = 0; i < count; ++i) fn(i);
		return;
	}
	std::atomic<std::size_t> next = 0;
	std::atomic<bool> has_failed = false;
	const auto line = [&] {
		for (std::size_t i = next++; i < count && !has_failed; i = next++) {
			try {
				fn(i);
			} catch (...) {
				has_failed = true;
				throw;
			}
		}
	};
	std::vector<std::future<void>> lines;
	for (std::size_t i = 0; i < std::min(at_once, count); ++i) lines.push_back(std::async(std::launch::async, line));
	for (const std::future<void>& one : lines) one.wait();
	for (std::future<void>& one : lines) one.get();
}

}
