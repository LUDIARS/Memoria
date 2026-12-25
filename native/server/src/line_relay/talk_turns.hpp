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
public:
	//順番の札。捨てると、次の要求が進める
	class Ticket {
	public:
		Ticket(TalkTurns& turns, std::set<std::string> talks);
		~Ticket();
		Ticket(const Ticket&) = delete;
		Ticket& operator=(const Ticket&) = delete;

		//先に届いた、同じトークの要求が終わるまで待つ。印が立てば runtime::Stopped
		void wait(const runtime::StopFlag& stop) const;

	private:
		TalkTurns& turns_;
		std::uint64_t number_;
	};

	//要求が届いた順に呼ぶ
	[[nodiscard]] std::shared_ptr<const Ticket> take(std::set<std::string> talks) { return std::make_shared<const Ticket>(*this, std::move(talks)); }

private:
	std::mutex mutex_;
	std::condition_variable is_released_;
	std::map<std::uint64_t, std::set<std::string>> waiting_;		//札の番号の順
	std::uint64_t next_ = 1;
};

}
