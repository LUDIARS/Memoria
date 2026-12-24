// Domain: plugin-framework
#pragma once
//本体の面倒を見る: 動いていればつなぎ、いなければ起こし、答えるまで待つ
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <portus/log.hpp>
#include <portus/net.hpp>

#include "server_layout.hpp"
#include "server_process.hpp"
#include "window_notice.hpp"

namespace memoria::desktop {

struct SupervisorEvents {
	//どちらも、見張りのスレッドから呼ぶ
	std::function<void()> on_ready;
	std::function<void(NoticeKind, std::string)> on_silent;		//答えない。見張りは続け、答えたら on_ready を呼ぶ
};

//Thread-safety: start・watch・stop は窓のスレッドだけが呼ぶ。events は見張りのスレッドから呼び、その中から stop を呼ばない
class ServerSupervisor {
public:
	ServerSupervisor(int port, ServerSearch search, portus::Logger log, SupervisorEvents events);
	//見張りをやめる。起こした本体が残っていれば、すぐに止める (穏やかに止めるのは stop)
	~ServerSupervisor();
	ServerSupervisor(const ServerSupervisor&) = delete;
	ServerSupervisor& operator=(const ServerSupervisor&) = delete;

	void start();
	//画面が本体につながらなくなった。また答えるようになったら on_ready を呼ぶ
	void watch();
	//見張りをやめ、自分で起こした本体を止める。先からいた本体には触らない
	void stop(std::chrono::milliseconds patience);

	//stop の後に読む。起こしていなければ nullopt
	[[nodiscard]] std::optional<DWORD> server_exit_code() const;
	[[nodiscard]] bool started_server() const { return server_ != nullptr; }

private:
	void run();
	void look_after_start();
	[[nodiscard]] bool wait_for_answer(std::chrono::milliseconds limit);
	void launch();
	[[nodiscard]] std::string why_silent() const;
	bool pause(std::chrono::milliseconds time);		//やめる合図が来たら false
	void finish_thread();

	int port_;
	ServerSearch search_;
	portus::Logger log_;
	SupervisorEvents events_;
	std::shared_ptr<std::atomic<bool>> is_stopping_ = std::make_shared<std::atomic<bool>>(false);
	std::mutex mutex_;
	std::condition_variable woken_;
	bool is_watching_ = false;
	std::unique_ptr<ServerProcess> server_;		//見張りのスレッドが作り、合流した後に stop が使う
	std::string launch_failure_;
	std::thread thread_;
};

}
