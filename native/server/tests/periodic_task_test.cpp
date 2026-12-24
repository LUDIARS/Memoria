// Domain: service-runtime
#include "runtime/periodic_task.hpp"

#include <atomic>
#include <memory>
#include <stdexcept>
#include <thread>

#include "runtime/stop.hpp"
#include "runtime/wait.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace std::chrono_literals;

namespace {

void wait_until_count(const std::atomic<int>& count, int wanted) {
	while (count < wanted) std::this_thread::sleep_for(1ms);
}

}

TEST(periodic_repeats, "定期の処理: すぐに 1 回動き、失敗しても次の回へ進む") {
	std::atomic<int> count{ 0 };
	runtime::PeriodicTask task("t", [&] {
		if (++count == 2) throw std::runtime_error("だめ");
	}, portus::Logger{});
	task.schedule({ .first_delay = 0ms, .interval = 1ms });
	wait_until_count(count, 4);
	task.stop();
	const int stopped_at = count;
	task.schedule({});
	std::this_thread::sleep_for(20ms);
	CHECK_EQ(count.load(), stopped_at);
}

TEST(periodic_once, "定期の処理: 間隔が 0 なら 1 回だけ動き、頼めばまた動く") {
	std::atomic<int> count{ 0 };
	runtime::PeriodicTask task("t", [&] { ++count; }, portus::Logger{});
	task.schedule({ .first_delay = 5ms });
	wait_until_count(count, 1);
	std::this_thread::sleep_for(20ms);
	CHECK_EQ(count.load(), 1);
	task.schedule({});
	wait_until_count(count, 2);
}

TEST(periodic_reschedule, "定期の処理: 入れ直すと前の予定は消え、休ませると動かない") {
	std::atomic<int> count{ 0 };
	runtime::PeriodicTask task("t", [&] { ++count; }, portus::Logger{});
	task.schedule({ .first_delay = 1h, .interval = 1h });
	task.schedule({ .first_delay = 0ms, .interval = 1h });
	wait_until_count(count, 1);
	task.schedule({ .first_delay = 30ms, .interval = 1ms });
	task.pause();
	std::this_thread::sleep_for(60ms);
	CHECK_EQ(count.load(), 1);
}

TEST(periodic_stop, "定期の処理: 次の回を待っている間も、仕事の間を置いている間も、すぐ止まる") {
	const auto start = std::chrono::steady_clock::now();
	const auto flag = std::make_shared<std::atomic<bool>>(false);
	std::atomic<int> count{ 0 };
	bool has_finished = false;
	{
		runtime::PeriodicTask sleeping("a", [] {}, portus::Logger{});
		sleeping.schedule({ .first_delay = 1h, .interval = 1h });
		runtime::PeriodicTask working("b", [&] {
			++count;
			runtime::wait_for(1h, flag);
			has_finished = true;
		}, portus::Logger{});
		working.schedule({ .first_delay = 0ms, .interval = 1ms });
		wait_until_count(count, 1);
		*flag = true;
		working.stop();
	}
	CHECK(!has_finished);
	CHECK(std::chrono::steady_clock::now() - start < 10s);
}
