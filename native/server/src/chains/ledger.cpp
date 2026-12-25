// Domain: service-runtime
#include "chains/ledger.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <future>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include <portus/util.hpp>

namespace memoria::server::chains {

using portus::ChainHttpAnswer;

namespace {

constexpr std::chrono::seconds kAnswerLimit{ 15 };	//規定時間の上限 (10 秒) より長く。ここに来るのは、記録を書けないとき

ChainHttpAnswer unavailable() {
	return portus::chain_http_refusal(portus::ChainError::unavailable);
}

ChainHttpAnswer wait_for(std::future<ChainHttpAnswer> answer) {
	if (answer.wait_for(kAnswerLimit) != std::future_status::ready) return unavailable();
	try {
		return answer.get();
	} catch (const std::future_error&) {
		return unavailable();	//本体が終わるので、答えずに手放した
	}
}

}

Ledger::Ledger(const std::filesystem::path& data_dir, portus::Logger log) : log_(std::move(log)), store_(data_dir), desk_(store_, log_), background_(log_) {}

Ledger::~Ledger() {
	request_stop();
	join();
}

void Ledger::declare(const Operation& operation) {
	for (const auto& [number, known] : operations_) {
		if (number == operation.number && known.root == operation.root) return;
		if (number == operation.number || known.root == operation.root) throw std::logic_error("chain operation declared twice: " + operation.root);
	}
	operations_.emplace(operation.number, operation);
}

void Ledger::start() {
	if (thread_.joinable()) return;
	desk_.restore(operations_, portus::now_ms());
	thread_ = std::thread([this] { run_all(); });
}

//---- 仕事

Ledger::NewWork Ledger::make_work() {
	auto signals = std::make_shared<WorkSignals>();
	std::uint64_t id = 0;
	{
		const std::lock_guard lock(mutex_);
		id = next_work_++;
		std::erase_if(signals_, [](const std::weak_ptr<WorkSignals>& known) { return known.expired(); });
		signals_.push_back(signals);
		if (is_stopping_) *signals->stop = true;
	}
	Work::Observer observer{
		.report = [this, id](WorkEvent event) {
			post([this, id, event = std::move(event)](std::int64_t now_ms) { desk_.report(id, event, now_ms); });
		},
		.on_record = [this, id](const std::string& record) {
			post([this, id, record](std::int64_t) { desk_.set_record(id, record); });
		},
		.on_dropped = [this, id] {
			post([this, id](std::int64_t now_ms) { desk_.drop_work(id, now_ms); });
		},
	};
	return { id, signals, std::make_shared<Work>(signals, std::move(observer)) };
}

WorkPtr Ledger::open(const std::string& lane, const std::string& target) {
	NewWork made = make_work();
	post([this, id = made.id, signals = made.signals, name = WorkName{ lane, target }](std::int64_t) { desk_.add_work(id, name, signals, true); });
	return made.work;
}

void Ledger::run_in_background(const WorkPtr& work, Body body) {
	background_.start([work, body = std::move(body)] { work->run(body); });
}

portus::Json Ledger::run_here(const std::string& lane, const std::string& target, const Body& body) {
	portus::Json data;
	open(lane, target)->run([&](Step& step) { return data = body(step); });
	return data;
}

//---- 受付

std::future<ChainHttpAnswer> Ledger::ask(std::function<void(HttpAnswer, std::int64_t now_ms)> request) {
	auto promise = std::make_shared<HttpAnswer>();
	std::future<ChainHttpAnswer> answer = promise->get_future();
	post([request = std::move(request), promise = std::move(promise)](std::int64_t now_ms) { request(std::move(*promise), now_ms); });
	return answer;
}

ChainHttpAnswer Ledger::begin(const Operation& operation, const portus::ChainContext& context, const portus::Json& params, const Order& order) {
	const std::string digest = portus::chain_request_digest(operation.number, portus::kChainContractVersion, params);
	if (digest.empty()) return portus::chain_http_refusal(portus::ChainError::invalid_argument);
	const StartRequest request{ .operation = &operation, .context = context, .digest = digest, .target = order.target };
	auto placed = std::make_shared<std::promise<WorkPtr>>();		//頼みが捨てられたら壊れて、下の get が戻る
	std::future<WorkPtr> to_launch = placed->get_future();
	std::future<ChainHttpAnswer> answer = ask([this, request, placed = std::move(placed)](HttpAnswer to, std::int64_t now_ms) {
		WorkPtr opened;
		desk_.start(request, std::move(to), [&] {
			NewWork made = make_work();
			opened = std::move(made.work);
			return std::pair(made.id, made.signals);
		}, now_ms);
		placed->set_value(std::move(opened));
	});
	try {
		//積めなければ仕事はここで捨てられ、チェーンは「途中で終わった」になる
		if (const WorkPtr work = to_launch.get()) order.launch(work);
	} catch (const std::future_error&) {
		return unavailable();
	} catch (const std::exception& error) {
		log_.error("[chains] cannot launch " + operation.root + ": " + error.what());
	}
	return wait_for(std::move(answer));
}

ChainHttpAnswer Ledger::read(bool is_same_machine, const portus::ReadChainRequest& request) {
	return wait_for(ask([this, subject = std::string(subject_of(is_same_machine)), request](HttpAnswer answer, std::int64_t now_ms) {
		desk_.read(subject, request, std::move(answer), now_ms);
	}));
}

ChainHttpAnswer Ledger::cancel(bool is_same_machine, const portus::CancelChainRequest& request) {
	return wait_for(ask([this, subject = std::string(subject_of(is_same_machine)), request](HttpAnswer answer, std::int64_t now_ms) {
		desk_.cancel(subject, request, std::move(answer), now_ms);
	}));
}

std::optional<portus::ChainKey> Ledger::watch(bool is_same_machine, const std::string& root, const std::string& target) {
	const auto known = std::ranges::find_if(operations_, [&](const auto& item) { return item.second.root == root; });
	if (known == operations_.end() || (known->second.is_same_machine_only && !is_same_machine)) return std::nullopt;
	auto promise = std::make_shared<std::promise<std::optional<portus::ChainKey>>>();
	std::future<std::optional<portus::ChainKey>> found = promise->get_future();
	post([this, &operation = known->second, target, promise = std::move(promise)](std::int64_t now_ms) { promise->set_value(desk_.watch(operation, target, now_ms)); });
	if (found.wait_for(kAnswerLimit) != std::future_status::ready) return std::nullopt;
	try {
		return found.get();
	} catch (const std::future_error&) {
		return std::nullopt;	//本体が終わるので、答えずに手放した
	}
}

//---- 画面

void Ledger::join_screen(const std::shared_ptr<portus::WebSocket>& socket, bool is_same_machine) {
	std::uint64_t id = 0;
	{
		const std::lock_guard lock(mutex_);
		id = next_screen_;
		next_screen_ += 2;
	}
	socket->on_message = [this, id](std::string_view text, bool is_binary) {
		if (!is_binary) post([this, id, message = std::string(text)](std::int64_t now_ms) { desk_.receive(id, message, now_ms); });
	};
	socket->on_close = [this, id, inner = std::move(socket->on_close)](int code, std::string_view reason) {
		if (inner) inner(code, reason);
		post([this, id](std::int64_t) { desk_.remove_screen(id); });
	};
	post([this, id, socket, subject = std::string(subject_of(is_same_machine))](std::int64_t) { desk_.add_screen(id, { socket, subject }); });
}

//---- 台帳の糸

void Ledger::post(Task task) {
	{
		const std::lock_guard lock(mutex_);
		if (is_joining_) return;
		tasks_.push_back(std::move(task));
	}
	has_task_.notify_one();
}

//1 つの頼みの失敗で、ほかのチェーンを止めない
void Ledger::run_safely(const Task& task) const {
	try {
		task(portus::now_ms());
	} catch (const std::exception& error) {
		log_.error(std::string("[chains] ") + error.what());
	}
}

void Ledger::run_all() {
	std::unique_lock lock(mutex_);
	while (!is_joining_) {
		const std::optional<std::int64_t> due = desk_.next_due();
		const auto has_work = [this] { return is_joining_ || !tasks_.empty(); };
		if (due) has_task_.wait_for(lock, std::chrono::milliseconds(std::max<std::int64_t>(0, *due - portus::now_ms())), has_work);
		else has_task_.wait(lock, has_work);
		std::deque<Task> tasks;
		tasks.swap(tasks_);
		lock.unlock();
		for (const Task& task : tasks) run_safely(task);
		run_safely([this](std::int64_t now_ms) { desk_.tick(now_ms); });
		tasks.clear();		//仕事や接続を手放すと post が呼ばれるので、鍵の外で片付ける
		lock.lock();
	}
}

void Ledger::request_stop() {
	const std::lock_guard lock(mutex_);
	is_stopping_ = true;
	for (const std::weak_ptr<WorkSignals>& known : signals_) {
		if (const auto signals = known.lock()) *signals->stop = true;
	}
}

void Ledger::join() {
	background_.join();
	{
		const std::lock_guard lock(mutex_);
		is_joining_ = true;
	}
	has_task_.notify_one();
	if (thread_.joinable()) thread_.join();
	std::deque<Task> dropped;
	{
		const std::lock_guard lock(mutex_);
		dropped.swap(tasks_);
	}
	desk_.close();
}

}
