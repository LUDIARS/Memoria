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

TalkTurns::Ticket::Ticket(std::shared_ptr<State> state, std::set<std::string> talks) : state_(std::move(state)) {
	const std::lock_guard lock(state_->mutex);
	number_ = state_->next++;
	state_->waiting.emplace(number_, std::move(talks));
}

TalkTurns::Ticket::~Ticket() {
	{
		const std::lock_guard lock(state_->mutex);
		state_->waiting.erase(number_);
	}
	state_->is_released.notify_all();
}

void TalkTurns::Ticket::wait(const runtime::StopFlag& stop) const {
	std::unique_lock lock(state_->mutex);
	const std::set<std::string>& mine = state_->waiting.at(number_);
	const auto is_my_turn = [&] {
		return std::ranges::none_of(std::ranges::subrange(state_->waiting.begin(), state_->waiting.find(number_)), [&](const auto& earlier) {
			return std::ranges::any_of(earlier.second, [&](const std::string& talk) { return mine.contains(talk); });
		});
	};
	while (!is_my_turn()) {
		if (runtime::is_stopped(stop)) throw runtime::Stopped{};
		state_->is_released.wait_for(lock, kStopCheck);
	}
}

}
