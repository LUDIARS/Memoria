// Domain: line-integration
#pragma once
//同じトークの要求を、届いた順に 1 つずつ進める。「つなぐ」の次の発言が、つながった後のものとして扱われるため
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>

#include "runtime/stop.hpp"

namespace memoria::server::line_relay {

//Thread-safety: thread-safe
class TalkTurns {
	struct State;

public:
	//順番の札。捨てると、次の要求が進める。TalkTurns より長く持っていてよい
	class Ticket {
	public:
		Ticket(std::shared_ptr<State> state, std::set<std::string> talks);
		~Ticket();
		Ticket(const Ticket&) = delete;
		Ticket& operator=(const Ticket&) = delete;

		//先に届いた、同じトークの要求が終わるまで待つ。印が立てば runtime::Stopped
		void wait(const runtime::StopFlag& stop) const;

	private:
		const std::shared_ptr<State> state_;
		std::uint64_t number_ = 0;
	};

	//要求が届いた順に呼ぶ
	[[nodiscard]] std::shared_ptr<const Ticket> take(std::set<std::string> talks) { return std::make_shared<const Ticket>(state_, std::move(talks)); }

private:
	struct State {
		std::mutex mutex;
		std::condition_variable is_released;
		std::map<std::uint64_t, std::set<std::string>> waiting;		//札の番号の順
		std::uint64_t next = 1;
	};

	const std::shared_ptr<State> state_ = std::make_shared<State>();
};

}
