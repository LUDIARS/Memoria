// Domain: discord-integration
#pragma once
//Discord の Gateway へつないだままにする。切れたら、間を置いてつなぎ直す (続きから、だめなら始めから)
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <portus/event_loop.hpp>
#include <portus/log.hpp>

#include "discord/gateway_protocol.hpp"

namespace portus {
class WebSocket;
}

namespace memoria::server::discord {

struct GatewayPace {
	std::chrono::milliseconds first_retry{ 500 };		//失敗が続くと 2 倍ずつ延ばす
	std::chrono::milliseconds longest_retry{ 5 * 60 * 1000 };
	std::chrono::milliseconds between_identifies{ 5'000 };		//Discord の決まり
	std::chrono::milliseconds establishing{ 60'000 };			//つなぎ始めから、使えるようになるまで
};

struct GatewayDeps {
	std::string token;
	//行き先 (wss://…) を聞く。通信してよい。token が断られたなら nullopt、そのほかの失敗は std::exception、停止は runtime::Stopped
	std::function<std::optional<std::string>()> find_url;
	//届いた出来事を順に渡す。つなぎの見張りと同じスレッドなので、待つ仕事をしないこと
	std::function<void(GatewayEvent)> on_event;
	bool allows_plain_text = false;		//ws:// を許すか (見比べの偽の相手だけ)
	portus::Logger log;
	GatewayPace pace = {};
};

//Thread-safety: thread-compatible。on_event は中のスレッドで呼ぶ。その中から stop を呼ばない
class Gateway {
public:
	explicit Gateway(GatewayDeps deps);
	~Gateway();
	Gateway(const Gateway&) = delete;
	Gateway& operator=(const Gateway&) = delete;

	void start();
	//つなぎを閉じて、スレッドが終わるのを待つ。この後 on_event は呼ばれない
	void stop();

private:
	struct Ending {
		Recovery recovery = Recovery::none;
		bool was_established = false;		//READY か RESUMED まで進んだか
	};

	void run();
	//行き先を決めてつなぎ、切れるまで待つ
	[[nodiscard]] Ending stay_connected();
	//長くは待たない間。止めるときは false
	[[nodiscard]] bool pause(std::chrono::milliseconds time);

	//ここから下は loop_ のスレッドで動く
	void open(const std::string& url);
	void close(int code);
	void react(GatewayProtocol::Reaction reaction);
	void start_heartbeat(std::int64_t interval_ms);
	void end(Recovery recovery);

	const GatewayDeps deps_;
	GatewayProtocol protocol_;
	std::shared_ptr<portus::WebSocket> socket_;
	std::vector<std::uint64_t> timers_;
	bool is_established_ = false;

	int failed_resumes_ = 0;			//ここから 2 つは runner_ だけが使う
	std::optional<std::chrono::steady_clock::time_point> last_identify_;
	std::mutex mutex_;
	std::condition_variable changed_;
	std::optional<Ending> ending_;
	bool is_stopping_ = false;
	portus::LoopThread loop_;		//上のものを使うので後に置く
	std::thread runner_;
};

}
