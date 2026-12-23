#include "jobs/fifo_queue.hpp"

#include <atomic>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "jobs/queues.hpp"
#include "jobs/requests.hpp"
#include "runtime/stop.hpp"
#include "test.hpp"

using namespace memoria::server;
using jobs::FifoQueue;
using portus::Json;

namespace {

Json meta(const char* kind) {
	return Json::object({ { "kind", kind } });
}

}

TEST(queue_order, "待ち行列: 積んだ順に 1 つずつ動き、失敗しても次へ進む") {
	FifoQueue queue{ portus::Logger{} };
	std::string order;
	std::future<void> last;
	for (int i = 0; i < 5; ++i) {
		last = queue.enqueue(meta("t"), [&order, i] {
			order += std::to_string(i);
			if (i == 2) throw std::runtime_error("だめ");
		});
	}
	last.wait();
	CHECK_STR(order, "01234");
	const Json state = queue.snapshot();
	CHECK_EQ(state.at("depth"), Json(0));
	CHECK_EQ(state.at("history").items().size(), std::size_t{ 5 });
	CHECK_STR(state.at("history").items()[2].at("status").as_string(), "error");
	CHECK_STR(state.at("history").items()[2].at("error").as_string(), "だめ");
}

TEST(queue_history_limit, "待ち行列: 履歴は新しい順に、決めた数だけ残す") {
	FifoQueue queue{ portus::Logger{}, 2 };
	std::future<void> last;
	for (int i = 0; i < 4; ++i) last = queue.enqueue(meta("t"), [] {});
	last.wait();
	const Json state = queue.snapshot();
	const auto& history = state.at("history").items();
	CHECK_EQ(history.size(), std::size_t{ 2 });
	CHECK_EQ(history.front().at("seq"), Json(4));
}

TEST(queue_concurrent, "待ち行列: いくつものスレッドから積まれ、覗かれても、同時に動くのは 1 つ") {
	constexpr int kThreads = 4;
	constexpr int kJobs = 50;
	FifoQueue queue{ portus::Logger{} };
	int ran = 0;	//鍵なしで足す。2 つ同時に動けば TSan が見つける
	std::atomic<bool> is_done{ false };
	std::thread reader([&] {
		while (!is_done) (void)queue.snapshot();
	});
	std::vector<std::thread> writers;
	for (int i = 0; i < kThreads; ++i) {
		writers.emplace_back([&] {
			for (int j = 0; j < kJobs; ++j) queue.enqueue(meta("t"), [&ran] { ++ran; }).wait();
		});
	}
	for (std::thread& writer : writers) writer.join();
	is_done = true;
	reader.join();
	CHECK_EQ(ran, kThreads * kJobs);
}

TEST(queue_stop, "待ち行列: 止めると、待っている仕事は動かず、打ち切られた仕事は失敗として残らない") {
	FifoQueue queue{ portus::Logger{} };
	std::atomic<bool> is_stopping{ false };
	std::atomic<int> ran{ 0 };
	std::future<void> first = queue.enqueue(meta("t"), [&] {
		++ran;
		while (!is_stopping) std::this_thread::yield();
		throw runtime::Stopped{};
	});
	std::future<void> second = queue.enqueue(meta("t"), [&] { ++ran; });
	while (!queue.status().is_running) std::this_thread::yield();
	is_stopping = true;
	queue.request_stop();
	queue.join();
	first.wait();
	second.wait();
	queue.enqueue(meta("t"), [&] { ++ran; }).wait();
	CHECK_EQ(ran.load(), 1);
	CHECK_STR(queue.snapshot().dump(), R"({"depth":0,"running":false,"items":[],"history":[]})");
}

TEST(queue_not_ported, "待ち行列: まだ移していない仕事は、はっきり失敗として残る") {
	jobs::Queues queues{ portus::Logger{} };
	const jobs::Requests requests = jobs::not_ported_requests(queues);
	requests.summary(7);
	requests.domain("https://example.com/");
	while (queues.summary.status().depth > 0) std::this_thread::yield();
	const Json state = queues.snapshot();
	const Json& failed = state.at("history").items().front();	//要約は外側にも並ぶ
	CHECK_EQ(failed.at("bookmarkId"), Json(7));
	CHECK_STR(failed.at("status").as_string(), "error");
	CHECK_STR(failed.at("error").as_string(), "要約 (C2) はまだ C++ 版に移していません");
	queues.stop();
}
