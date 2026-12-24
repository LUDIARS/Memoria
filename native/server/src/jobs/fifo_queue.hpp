// Domain: service-runtime
#pragma once
//積んだ順に 1 つずつ動かす待ち行列 (server/queue.ts の FifoQueue)。外から今の様子を覗ける
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <thread>

#include <portus/json.hpp>
#include <portus/log.hpp>

namespace memoria::server::jobs {

//Thread-safety: thread-safe。仕事は中の 1 本のスレッドで順に動き、仕事の中から enqueue してよい。join は仕事の中から呼ばない
class FifoQueue {
public:
	//例外で終われば失敗として履歴に残り、次の仕事へ進む
	using Job = std::function<void()>;

	struct Status {
		std::size_t depth = 0;		//動いているものと待っているもの
		bool is_running = false;
	};

	static constexpr std::size_t kDefaultHistoryLimit = 50;

	explicit FifoQueue(portus::Logger log, std::size_t history_limit = kDefaultHistoryLimit);
	~FifoQueue();
	FifoQueue(const FifoQueue&) = delete;
	FifoQueue& operator=(const FifoQueue&) = delete;

	//meta (kind・title など) は画面に出す情報で、snapshot の項目にそのまま混ざる。
	//戻り値は、その仕事が終わる (失敗・取り消しも含む) のを待ちたいときに wait() だけを使う。止めたあとは積まずに捨てる
	std::future<void> enqueue(portus::Json meta, Job job);

	[[nodiscard]] Status status() const;
	//{ depth, running, items, history }。history は新しい順
	[[nodiscard]] portus::Json snapshot() const;

	//待っている仕事を捨て、新しい仕事を受けない。動いている仕事は、その仕事が見ている停止の印で終わる
	void request_stop();
	//動いている仕事が終わるのを待つ。request_stop の後に呼ぶ
	void join();

private:
	enum class State { queued, running, done, failed };

	struct Item {
		std::int64_t seq = 0;
		portus::Json meta;
		Job job;
		std::promise<void> finished;
		State state = State::queued;
		std::int64_t enqueued_at = 0;
		std::int64_t started_at = 0;
		std::int64_t finished_at = 0;
		std::string error;
	};

	static portus::Json describe(const Item& item);
	[[nodiscard]] bool has_running() const;		//鍵を持って呼ぶ
	void run_all();

	const portus::Logger log_;
	const std::size_t history_limit_;
	mutable std::mutex mutex_;
	std::condition_variable has_work_;
	std::deque<Item> items_;				//先頭が動いているもの
	std::deque<portus::Json> history_;
	std::int64_t next_seq_ = 1;
	bool is_stopping_ = false;
	std::thread worker_;					//最初の仕事が来たときに起こす
};

}
