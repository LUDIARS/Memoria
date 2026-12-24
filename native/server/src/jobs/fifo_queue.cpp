// Domain: service-runtime
#include "jobs/fifo_queue.hpp"

#include <exception>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::jobs {

using portus::Json;

namespace {

struct Outcome {
	std::optional<std::string> error;
};

//終了のために打ち切られたら nullopt
std::optional<Outcome> run_job(const FifoQueue::Job& job) {
	try {
		job();
		return Outcome{};
	} catch (const runtime::Stopped&) {
		return std::nullopt;
	} catch (const std::exception& error) {
		return Outcome{ error.what() };
	} catch (...) {
		return Outcome{ "unknown exception" };
	}
}

}

FifoQueue::FifoQueue(portus::Logger log, std::size_t history_limit) : log_(std::move(log)), history_limit_(history_limit) {}

FifoQueue::~FifoQueue() {
	request_stop();
	join();
}

std::future<void> FifoQueue::enqueue(Json meta, Job job) {
	Item item;
	item.meta = std::move(meta);
	item.job = std::move(job);
	item.enqueued_at = portus::now_ms();
	std::future<void> finished = item.finished.get_future();
	{
		const std::lock_guard lock(mutex_);
		if (is_stopping_) return finished;
		if (!worker_.joinable()) worker_ = std::thread([this] { run_all(); });
		item.seq = next_seq_++;
		items_.push_back(std::move(item));
	}
	has_work_.notify_one();
	return finished;
}

FifoQueue::Status FifoQueue::status() const {
	const std::lock_guard lock(mutex_);
	return { items_.size(), has_running() };
}

Json FifoQueue::snapshot() const {
	const std::lock_guard lock(mutex_);
	Json items = Json::array();
	for (const Item& item : items_) items.push_back(describe(item));
	Json history = Json::array();
	for (const Json& item : history_) history.push_back(item);
	return Json::object({
		{ "depth", items_.size() },
		{ "running", has_running() },
		{ "items", std::move(items) },
		{ "history", std::move(history) },
	});
}

void FifoQueue::request_stop() {
	std::deque<Item> dropped;	//仕事が掴んでいるものは、鍵の外で片付ける
	{
		const std::lock_guard lock(mutex_);
		is_stopping_ = true;
		const auto first_waiting = items_.begin() + (has_running() ? 1 : 0);
		dropped.assign(std::make_move_iterator(first_waiting), std::make_move_iterator(items_.end()));
		items_.erase(first_waiting, items_.end());
	}
	has_work_.notify_one();
}

void FifoQueue::join() {
	if (worker_.joinable()) worker_.join();
}

bool FifoQueue::has_running() const {
	return !items_.empty() && items_.front().state == State::running;
}

Json FifoQueue::describe(const Item& item) {
	const auto time = [](std::int64_t at) { return at == 0 ? Json() : Json(at); };
	const char* status = "queued";
	if (item.state == State::running) status = "running";
	else if (item.state == State::done) status = "done";
	else if (item.state == State::failed) status = "error";

	Json out = Json::object({ { "seq", item.seq } });
	for (const auto& [key, value] : item.meta.members()) out.set(key, value);
	out.set("status", status);
	out.set("enqueuedAt", time(item.enqueued_at));
	out.set("startedAt", time(item.started_at));
	out.set("finishedAt", time(item.finished_at));
	out.set("error", item.state == State::failed ? Json(item.error) : Json());
	return out;
}

void FifoQueue::run_all() {
	std::unique_lock lock(mutex_);
	while (true) {
		has_work_.wait(lock, [this] { return is_stopping_ || !items_.empty(); });
		if (items_.empty()) return;
		Item& item = items_.front();	//後ろに足されても、先頭の場所は変わらない (std::deque)
		item.state = State::running;
		item.started_at = portus::now_ms();
		const Job job = std::move(item.job);
		std::promise<void> finished = std::move(item.finished);

		lock.unlock();
		const std::optional<Outcome> outcome = run_job(job);
		lock.lock();

		if (outcome) {
			item.finished_at = portus::now_ms();
			item.state = outcome->error ? State::failed : State::done;
			item.error = outcome->error.value_or("");
			history_.push_front(describe(item));
			if (history_.size() > history_limit_) history_.pop_back();
			if (outcome->error) log_.error("[queue] task " + js::trimmed(item.meta.at("kind")) + "#" + std::to_string(item.seq) + " failed: " + item.error);
		}
		items_.pop_front();
		finished.set_value();
	}
}

}
