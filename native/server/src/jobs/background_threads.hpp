// Domain: service-runtime
#pragma once
//列に並べない裏の仕事を、1 件に 1 本の糸で動かす。同時に動く数は、頼む側が抑える
#include <functional>
#include <list>
#include <mutex>
#include <thread>
#include <utility>

#include <portus/log.hpp>

namespace memoria::server::jobs {

//Thread-safety: thread-safe。join は仕事の中から呼ばない
class BackgroundThreads {
public:
	explicit BackgroundThreads(portus::Logger log) : log_(std::move(log)) {}
	~BackgroundThreads() { join(); }
	BackgroundThreads(const BackgroundThreads&) = delete;
	BackgroundThreads& operator=(const BackgroundThreads&) = delete;

	//失敗はログに残す。join の後は動かさずに捨てる
	void start(std::function<void()> job);
	//動いている仕事が終わるのを待つ。仕事が見ている停止の印を、先に立てておく
	void join();

private:
	struct Running {
		std::thread thread;
		bool is_done = false;
	};

	void run(const std::function<void()>& job, Running& self);

	const portus::Logger log_;
	std::mutex mutex_;
	std::list<Running> running_;	//ほかが抜けても、それぞれの場所は変わらない
	bool is_joining_ = false;
};

}
