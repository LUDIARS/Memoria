// Domain: service-runtime
#pragma once
//決まった間隔で繰り返す仕事 (Node 版の setInterval と setTimeout)。1 つの仕事に 1 本のスレッドを使い、重ねて動かさない
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <portus/log.hpp>

namespace memoria::server::runtime {

//Thread-safety: thread-safe。work は中の 1 本のスレッドで動き、その中から schedule・pause を呼んでよい。stop は 1 つのスレッドだけが呼び、work の中からは呼ばない
class PeriodicTask {
public:
	struct Schedule {
		std::chrono::milliseconds first_delay{ 0 };		//0 ならすぐ
		std::chrono::milliseconds interval{ 0 };		//0 なら 1 回だけ
	};
	//失敗 (std::exception) は name を付けてログに残し、次の回へ進む。
	//通信や子プロセスを待つなら App の停止の印を自分で見て、Stopped を投げて戻る
	using Work = std::function<void()>;

	PeriodicTask(std::string name, Work work, portus::Logger log);
	~PeriodicTask();
	PeriodicTask(const PeriodicTask&) = delete;
	PeriodicTask& operator=(const PeriodicTask&) = delete;

	//前の予定を捨てて入れ直す。動いている回は最後まで続き、その後に新しい予定で動く
	void schedule(Schedule plan);
	//予定を捨てる。動いている回は最後まで続く
	void pause();
	//動いている回が終わるのを待つ。この後の schedule は何もしない
	void stop();

private:
	using Clock = std::chrono::steady_clock;

	void run_until_stopped();
	void run_once() const;

	const std::string name_;
	const Work work_;
	const portus::Logger log_;
	std::mutex mutex_;
	std::condition_variable changed_;
	std::optional<Clock::time_point> next_;
	std::chrono::milliseconds interval_{ 0 };
	bool is_stopping_ = false;
	std::thread worker_;		//最初の予定が入ったときに起こす
};

}
