// Domain: line-integration
#include "line_relay/talk_turns.hpp"

#include <algorithm>
#include <chrono>
#include <ranges>
#include <utility>

namespace memoria::server::line_relay {

namespace {

constexpr std::chrono::milliseconds kStopCheck{ 200 };

}

TalkTurns::Ticket::Ticket(TalkTurns& turns, std::set<std::string> talks) : turns_(turns) {
	const std::lock_guard lock(turns_.mutex_);
	number_ = turns_.next_++;
	turns_.waiting_.emplace(number_, std::move(talks));
}

TalkTurns::Ticket::~Ticket() {
	{
		const std::lock_guard lock(turns_.mutex_);
		turns_.waiting_.erase(number_);
	}
	turns_.is_released_.notify_all();
}

void TalkTurns::Ticket::wait(const runtime::StopFlag& stop) const {
	std::unique_lock lock(turns_.mutex_);
	const std::set<std::string>& mine = turns_.waiting_.at(number_);
	const auto is_my_turn = [&] {
		return std::ranges::none_of(std::ranges::subrange(turns_.waiting_.begin(), turns_.waiting_.find(number_)), [&](const auto& earlier) {
			return std::ranges::any_of(earlier.second, [&](const std::string& talk) { return mine.contains(talk); });
		});
	};
	while (!is_my_turn()) {
		if (runtime::is_stopped(stop)) throw runtime::Stopped{};
		turns_.is_released_.wait_for(lock, kStopCheck);
	}
}

}
