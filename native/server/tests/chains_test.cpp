// Domain: service-runtime
//台帳・仕事・口・画面の相乗りを、本物の糸と記録のファイルで確かめる
#include "chains/routes.hpp"
#include "chains/side_by_side.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <latch>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <portus/event_loop.hpp>
#include <portus/http.hpp>

#include "chains/refusal.hpp"
#include "http/waiting_limit.hpp"
#include "locations/live_feed.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using chains::Step;
using portus::Json;

namespace {

constexpr const char* kChainA = "11111111-1111-4111-8111-111111111111";
constexpr const char* kChainB = "22222222-2222-4222-8222-222222222222";
constexpr const char* kChainC = "33333333-3333-4333-8333-333333333333";
constexpr std::int64_t kShortWaitMs = 50;

chains::Operation report_operation() {
	return { .number = 0x1000, .root = "report", .timeout_ms = 60'000, .lane = "reports", .max_running = 2, .wait_ms = kShortWaitMs };
}

template <class F>
bool eventually(F&& is_done) {
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
	while (!is_done() && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(std::chrono::milliseconds(2));
	return is_done();
}

//1 つの操作だけを持つ本体。仕事は 1 件ごとの糸で動かす
class Service {
public:
	using Body = std::function<Json(Step&, chains::Work&)>;

	Service(const std::filesystem::path& data_dir, chains::Operation operation, Body body) : ledger(data_dir, portus::Logger()), body_(std::move(body)) {
		portus::RouteDef today{ "POST", "/api/reports/{name}", [](portus::RequestContext&) { return portus::Reply(200, R"({"queued":true})"); } };
		const auto prepare = [this](const portus::RequestContext&, const Json& params) {
			const std::string name = params.at("name").as_string();
			if (name == "bad") throw chains::invalid_argument("name is not allowed");
			return chains::Order{ name, [this](const chains::WorkPtr& work) { launch(work); } };
		};
		table = chains::routes(ledger);
		table.push_back(chains::with_chain(std::move(today), std::move(operation), prepare, ledger));
		ledger.start();
	}
	~Service() {
		ledger.request_stop();
		threads_.clear();
		ledger.join();
	}

	void launch(const chains::WorkPtr& work) {
		++launched;
		const std::lock_guard lock(mutex_);
		threads_.emplace_back([this, work] {
			try {
				work->run([&](Step& step) { return body_(step, *work); });
			} catch (const std::exception&) {
			} catch (const runtime::Stopped&) {
				++stopped;
			}
		});
	}

	portus::Reply call(std::string_view method, const std::string& path, const std::string& body = "") const {
		const portus::Router router(table, { .strict_paths = true });
		const auto match = router.match(method, path);
		portus::RequestContext ctx;
		ctx.params = match->params;
		ctx.target = path;
		ctx.raw_query = match->raw_query;
		ctx.body = body;
		return match->def->handler(ctx);
	}
	Json start(const char* chain, const std::string& name = "a", const std::string& more = "") const {
		return Json::parse(call("POST", "/api/reports/" + name, start_body(chain, more)).body);
	}
	Json read(const char* chain, int after = 0) const {
		return Json::parse(call("GET", std::string("/api/chains/") + chain + "/1?afterSeq=" + std::to_string(after)).body);
	}
	Json cancel(const char* chain) const {
		return Json::parse(call("POST", std::string("/api/chains/") + chain + "/1/cancel", R"({"cancelId":"stop-1","reason":"user"})").body);
	}
	bool ends_as(const char* chain, const std::string& state) const {
		return eventually([&] { return read(chain).at("chainState").as_string() != "pending"; }) && read(chain).at("chainState").as_string() == state;
	}

	static std::string start_body(const char* chain, const std::string& more = "") {
		return std::string(R"({"ctx":{"chain":")") + chain + R"(","call":"1","unitLimit":256})" + more + "}";
	}

	chains::Ledger ledger;
	http::Routes table;
	std::atomic<int> launched = 0;
	std::atomic<int> stopped = 0;

private:
	Body body_;
	std::mutex mutex_;
	std::vector<std::jthread> threads_;
};

Json unit_named(const Json& envelope, std::string_view name) {
	for (const Json& unit : envelope.at("trace").items()) {
		if (unit.at("name").as_string() == name) return unit;
	}
	return Json();
}

std::string status_of(const Json& envelope, std::string_view name) {
	return unit_named(envelope, name).at("status").as_string();
}

//止められるまで動き続ける仕事
Json run_until_stopped(chains::Work& work) {
	while (!runtime::is_stopped(work.stop())) std::this_thread::sleep_for(std::chrono::milliseconds(1));
	throw runtime::Stopped{};
}

}

TEST(chains_fast_answer, "チェーン: すぐ終わる仕事は、始めた要求の答えに全部が入る") {
	const runtime::TempDir dir("memoria-chains");
	const Service service(dir.path(), report_operation(), [](Step& step, chains::Work&) {
		const int pages = step.run({ .name = "count", .key = "p1" }, [](Step& unit) {
			unit.result(Json::object({ { "pages", 3 } }));
			return 3;
		});
		return Json::object({ { "pages", pages } });
	});
	const Json envelope = service.start(kChainA);
	CHECK_STR(envelope.at("chainState").as_string(), "succeeded");
	CHECK_EQ(envelope.at("data").at("pages").as_number(), 3.0);
	const Json unit = unit_named(envelope, "count");
	CHECK_STR(unit.at("key").as_string(), "p1");
	CHECK_EQ(unit.at("result").at("pages").as_number(), 3.0);
	CHECK_STR(service.call("POST", "/api/reports/a", "{}").body, R"({"queued":true})");
	CHECK_STR(service.call("POST", "/api/reports/a", R"({"note":"\"ctx\""})").body, R"({"queued":true})");
	CHECK_EQ(service.launched.load(), 1);
}

TEST(chains_refusals, "チェーン: 断る理由は、状態と名前で分かる") {
	const runtime::TempDir dir("memoria-chains");
	const Service service(dir.path(), report_operation(), [](Step&, chains::Work&) { return Json::object(); });
	const auto refusal = [&](const portus::Reply& reply) { return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string(); };
	CHECK_STR(refusal(service.call("POST", "/api/reports/bad", Service::start_body(kChainA))), "400 MEMORIA_INVALID_ARGUMENT");
	CHECK_STR(refusal(service.call("POST", "/api/reports/a", R"({"ctx":{"chain":"x y","call":"1"}})")), "400 CHAIN_INVALID_ARGUMENT");
	CHECK_STR(refusal(service.call("POST", "/api/reports/a", Service::start_body(kChainA, R"(,"size":1.5)"))), "400 CHAIN_INVALID_ARGUMENT");
	CHECK_STR(refusal(service.call("GET", std::string("/api/chains/") + kChainB + "/1?afterSeq=0")), "404 CHAIN_NOT_FOUND");
	CHECK_STR(refusal(service.call("GET", std::string("/api/chains/") + kChainB + "/1?afterSeq=-1")), "400 CHAIN_INVALID_ARGUMENT");
	CHECK_STR(service.start(kChainA).at("chainState").as_string(), "succeeded");
	CHECK_STR(refusal(service.call("POST", "/api/reports/b", Service::start_body(kChainA))), "409 CHAIN_CONFLICT");
}

TEST(chains_slow_then_read, "チェーン: 長い仕事は途中の姿で答え、同じ要求の送り直しで二度動かさない") {
	const runtime::TempDir dir("memoria-chains");
	std::latch finish(1);
	const Service service(dir.path(), report_operation(), [&](Step& step, chains::Work&) {
		step.plan({ .name = "write", .after = "read" });
		step.run({ .name = "read" }, [](Step&) {});
		step.run({ .name = "write" }, [&](Step&) { finish.wait(); });
		return Json::object({ { "text", "done" } });
	});
	const Json pending = service.start(kChainA);
	CHECK_STR(pending.at("chainState").as_string(), "pending");
	CHECK_STR(status_of(pending, "read"), "succeeded");
	CHECK_STR(status_of(pending, "write"), "running");
	CHECK_STR(service.start(kChainA).at("chainState").as_string(), "pending");
	finish.count_down();
	CHECK(service.ends_as(kChainA, "succeeded"));
	const Json rest = service.read(kChainA, static_cast<int>(pending.at("seq").as_number()));
	CHECK(unit_named(rest, "read").is_null());
	CHECK_STR(status_of(rest, "write"), "succeeded");
	CHECK_EQ(service.launched.load(), 1);
}

TEST(chains_failures, "チェーン: 必須の単位の失敗で後ろを飛ばし、任意の単位の失敗では続ける") {
	const runtime::TempDir dir("memoria-chains");
	const Service service(dir.path(), report_operation(), [&](Step& step, chains::Work&) {
		step.plan({ .name = "write", .after = "ask" });
		const auto problem = step.attempt({ .name = "fetch", .failure = "fetch-failed" }, [](Step&) { throw std::runtime_error("secret reason"); });
		CHECK_STR(problem.value_or(""), "secret reason");
		step.run({ .name = "ask" }, [](Step&) { throw chains::Failure("llm-failed", true, "no answer"); });
		return Json::object();
	});
	const portus::Reply reply = service.call("POST", "/api/reports/a", Service::start_body(kChainA));
	const Json envelope = Json::parse(reply.body);
	CHECK_EQ(reply.status, 200);
	CHECK_STR(envelope.at("chainState").as_string(), "failed");
	CHECK_STR(unit_named(envelope, "report").at("error").at("kind").as_string(), "child-failed");
	CHECK_STR(unit_named(envelope, "fetch").at("error").at("kind").as_string(), "fetch-failed");
	CHECK_STR(unit_named(envelope, "ask").at("error").at("kind").as_string(), "llm-failed");
	CHECK_STR(status_of(envelope, "write"), "skipped");
	CHECK(reply.body.find("secret") == std::string::npos);
}

TEST(chains_bad_result, "チェーン: 運べない結果 (小数) と、捨てられた仕事は、待たせずに失敗で終わる") {
	const runtime::TempDir dir("memoria-chains");
	Service service(dir.path(), report_operation(), [&](Step&, chains::Work&) { return Json::object({ { "hours", 1.5 } }); });
	const Json envelope = service.start(kChainA);
	CHECK_STR(unit_named(envelope, "report").at("error").at("kind").as_string(), "bad-result");

	chains::WorkPtr dropped = service.ledger.open("reports", "b");
	CHECK_STR(service.start(kChainB, "b").at("chainState").as_string(), "pending");
	dropped.reset();
	CHECK(service.ends_as(kChainB, "failed"));
	CHECK_STR(unit_named(service.read(kChainB), "report").at("error").at("kind").as_string(), "interrupted");
}

TEST(chains_join, "チェーン: 同じ対象は 1 つの仕事を分け合い、最後の人が取り消すまで止まらない") {
	const runtime::TempDir dir("memoria-chains");
	const Service service(dir.path(), report_operation(), [](Step& step, chains::Work& work) {
		step.run({ .name = "read" }, [](Step& unit) { unit.result(Json::object({ { "rows", 2 } })); });
		return step.run({ .name = "write" }, [&](Step&) { return run_until_stopped(work); });
	});
	CHECK_STR(status_of(service.start(kChainA), "write"), "running");
	const Json second = service.start(kChainB);
	CHECK_EQ(unit_named(second, "read").at("result").at("rows").as_number(), 2.0);
	CHECK_STR(status_of(second, "write"), "running");
	CHECK_EQ(service.launched.load(), 1);

	CHECK_STR(service.cancel(kChainA).at("disposition").as_string(), "requested");
	CHECK(service.ends_as(kChainA, "cancelled"));
	CHECK_STR(service.read(kChainB).at("chainState").as_string(), "pending");
	CHECK_EQ(service.stopped.load(), 0);
	(void)service.cancel(kChainB);
	CHECK(service.ends_as(kChainB, "cancelled"));
	CHECK(eventually([&] { return service.stopped.load() == 1; }));
}

TEST(chains_join_todays_work, "チェーン: 今の口が始めた仕事に相乗りし、取り消しても仕事は続ける") {
	const runtime::TempDir dir("memoria-chains");
	std::latch finish(1);
	Service service(dir.path(), report_operation(), [&](Step& step, chains::Work& work) {
		step.run({ .name = "write" }, [&](Step&) { finish.wait(); });
		return Json::object({ { "is_stopped", runtime::is_stopped(work.stop()) } });
	});
	service.launch(service.ledger.open("reports", "a"));
	CHECK_STR(service.start(kChainA).at("chainState").as_string(), "pending");
	CHECK_STR(service.start(kChainB).at("chainState").as_string(), "pending");
	(void)service.cancel(kChainA);
	CHECK(service.ends_as(kChainA, "cancelled"));
	finish.count_down();
	CHECK(service.ends_as(kChainB, "succeeded"));
	CHECK(!service.read(kChainB).at("data").at("is_stopped").as_bool());
	CHECK_EQ(service.launched.load(), 1);
}

TEST(chains_busy, "チェーン: 組の数を超えたら断り、知っているチェーンの送り直しには答える") {
	const runtime::TempDir dir("memoria-chains");
	const Service service(dir.path(), report_operation(), [](Step&, chains::Work& work) { return run_until_stopped(work); });
	(void)service.start(kChainA, "a");
	(void)service.start(kChainB, "b");
	const portus::Reply busy = service.call("POST", "/api/reports/c", Service::start_body(kChainC));
	CHECK_EQ(busy.status, 429);
	CHECK(Json::parse(busy.body).at("error").at("retryable").as_bool());
	CHECK_STR(service.start(kChainA, "a").at("chainState").as_string(), "pending");
	(void)service.cancel(kChainA);
	CHECK(eventually([&] { return service.call("POST", "/api/reports/c", Service::start_body(kChainC)).status == 200; }));
}

TEST(chains_cancel_before_begin, "チェーン: 列で待っている間の取り消しは、すぐ終わり、仕事も始めない") {
	const runtime::TempDir dir("memoria-chains");
	const Service service(dir.path(), report_operation(), [](Step&, chains::Work&) { return Json::object(); });
	chains::Ledger ledger(dir.path() / "other", portus::Logger());
	const chains::Operation operation = report_operation();
	ledger.declare(operation);
	ledger.start();
	chains::WorkPtr waiting;
	const portus::ChainContext context{ .chain = kChainA, .wait_ms = {}, .deadline_ms = {} };
	(void)ledger.begin(operation, context, Json::object(), { "a", [&](const chains::WorkPtr& work) { waiting = work; } });
	(void)ledger.cancel(false, { kChainA, "1", "stop-1", "user" });
	CHECK_STR(Json::parse(ledger.read(false, { kChainA, "1", 0 }).body).at("chainState").as_string(), "cancelled");
	CHECK(eventually([&] { return waiting->is_cancelled(); }));
	bool has_begun = false;
	bool is_stopped = false;
	try {
		waiting->run([&](Step&) {
			has_begun = true;
			return Json::object();
		});
	} catch (const runtime::Stopped&) {
		is_stopped = true;
	}
	CHECK(is_stopped && !has_begun);
}

TEST(chains_restart, "チェーン: 残す操作は、再起動の後も結果が読め、途中のものは二度動かさずに終わる") {
	const runtime::TempDir dir("memoria-chains");
	chains::Operation operation = report_operation();
	operation.is_durable = true;
	{
		const Service service(dir.path(), operation, [](Step&, chains::Work& work) {
			if (work.stop()->load()) throw runtime::Stopped{};
			return Json::object({ { "text", "kept" } });
		});
		CHECK_STR(service.start(kChainA).at("chainState").as_string(), "succeeded");
	}
	{
		const Service service(dir.path(), operation, [](Step&, chains::Work& work) { return run_until_stopped(work); });
		CHECK_STR(service.start(kChainA).at("data").at("text").as_string(), "kept");
		CHECK_EQ(service.launched.load(), 0);
		CHECK_STR(service.start(kChainB, "b").at("chainState").as_string(), "pending");
	}
	const Service service(dir.path(), operation, [](Step&, chains::Work&) { return Json::object(); });
	const Json interrupted = service.start(kChainB, "b");
	CHECK_STR(interrupted.at("chainState").as_string(), "failed");
	CHECK_STR(unit_named(interrupted, "report").at("error").at("kind").as_string(), "interrupted");
	CHECK_EQ(service.launched.load(), 0);
	CHECK_STR(service.read(kChainA).at("data").at("text").as_string(), "kept");
}

TEST(chains_same_machine, "チェーン: この端末だけの口で始めたものは、ほかの端末から読めず、取り消せない") {
	const runtime::TempDir dir("memoria-chains");
	chains::Ledger ledger(dir.path(), portus::Logger());
	chains::Operation operation = report_operation();
	operation.is_same_machine_only = true;
	ledger.declare(operation);
	ledger.start();
	const portus::ChainContext context{ .chain = kChainA, .wait_ms = {}, .deadline_ms = {} };
	(void)ledger.begin(operation, context, Json::object(), { "a", [](const chains::WorkPtr& work) { work->run([](Step&) { return Json::object(); }); } });
	CHECK_EQ(ledger.read(true, { kChainA, "1", 0 }).status, 200);
	CHECK_EQ(ledger.read(false, { kChainA, "1", 0 }).status, 404);
	CHECK_EQ(ledger.cancel(false, { kChainA, "1", "stop-1", "user" }).status, 404);
}

TEST(chains_running, "チェーン: 動いている仕事は、始めた人でなくても見られる。見に来ただけでは始めず、見る人が何人でも番号は 1 つ") {
	const runtime::TempDir dir("memoria-chains");
	std::latch finish(1);
	Service service(dir.path(), report_operation(), [&](Step& step, chains::Work& work) {
		work.writes_to("12");
		step.run({ .name = "write" }, [&](Step&) { finish.wait(); });
		return Json::object({ { "text", "done" } });
	});
	const auto running = [&](const std::string& target) { return Json::parse(service.call("GET", "/api/chains/running?operation=report&target=" + target).body).at("chain").as_string(); };
	CHECK_STR(running("a"), "");
	CHECK_EQ(service.launched.load(), 0);
	service.launch(service.ledger.open("reports", "a"));
	const std::string chain = running("a");
	CHECK_EQ(chain.size(), std::string_view(kChainA).size());
	CHECK_STR(running("a"), chain);
	CHECK(eventually([&] { return running("12") == chain; }));
	CHECK_STR(running("b"), "");
	CHECK_STR(running(""), chain);
	CHECK_EQ(service.call("GET", "/api/chains/running?target=a").status, 400);
	finish.count_down();
	CHECK(service.ends_as(chain.c_str(), "succeeded"));
	CHECK_STR(running("a"), "");
	CHECK_EQ(service.launched.load(), 1);
}

TEST(chains_running_started, "チェーン: チェーンで始めた仕事は、その番号で見る。この端末だけの口のものは、ほかの端末に教えない") {
	const runtime::TempDir dir("memoria-chains");
	chains::Operation operation = report_operation();
	operation.is_same_machine_only = true;
	Service service(dir.path(), operation, [](Step&, chains::Work& work) { return run_until_stopped(work); });
	(void)service.start(kChainA);
	const auto seen = service.ledger.watch(true, "report", "a");
	CHECK_STR(seen ? seen->chain : "", kChainA);
	CHECK(!service.ledger.watch(false, "report", "a"));
	CHECK(!service.ledger.watch(true, "unknown", "a"));
}

TEST(chains_stopping, "チェーン: 本体が終わるときは仕事に印を立てるが、取り消しとは区別する") {
	const runtime::TempDir dir("memoria-chains");
	chains::Ledger ledger(dir.path(), portus::Logger());
	const chains::Operation operation = report_operation();
	ledger.declare(operation);
	ledger.start();
	const chains::WorkPtr before = ledger.open("reports", "a");
	ledger.request_stop();
	const chains::WorkPtr after = ledger.open("reports", "b");
	CHECK(runtime::is_stopped(before->stop()) && runtime::is_stopped(after->stop()));
	CHECK(!before->is_cancelled() && !after->is_cancelled());
	ledger.join();
	const portus::ChainContext context{ .chain = kChainA, .wait_ms = {}, .deadline_ms = {} };
	CHECK_EQ(ledger.begin(operation, context, Json::object(), { "a", [](const chains::WorkPtr&) {} }).status, 503);
}

TEST(chains_without_queue, "チェーン: 列の無い仕事は裏の糸で動かし、終わるときは印を立てて待つ。今の口は、その糸で動かして結果を受け取る") {
	const runtime::TempDir dir("memoria-chains");
	chains::Ledger ledger(dir.path(), portus::Logger());
	std::latch begun(1);
	std::atomic<bool> has_stopped = false;
	std::atomic<int> finished = 0;
	for (int i = 0; i < 3; ++i) ledger.run_in_background(ledger.open("reports", "quick"), [&](Step&) {
		++finished;
		return Json::object();
	});
	CHECK(eventually([&] { return finished.load() == 3; }));
	ledger.run_in_background(ledger.open("reports", "slow"), [&](Step& step) {
		begun.count_down();
		while (!runtime::is_stopped(step.stop())) std::this_thread::sleep_for(std::chrono::milliseconds(1));
		has_stopped = !step.is_cancelled();
		return Json::object();
	});
	CHECK_STR(ledger.run_here("reports", "here", [](Step&) { return Json("text"); }).as_string(), "text");
	CHECK_THROWS(ledger.run_here("reports", "here", [](Step&) -> Json { throw std::runtime_error("no"); }));
	begun.wait();
	ledger.request_stop();
	ledger.join();
	CHECK(has_stopped.load());
}

TEST(chains_declare_twice, "チェーン: 番号か名前が重なる宣言は、起動のときに分かる") {
	const runtime::TempDir dir("memoria-chains");
	chains::Ledger ledger(dir.path(), portus::Logger());
	chains::Operation operation = report_operation();
	ledger.declare(operation);
	ledger.declare(operation);
	operation.root = "other";
	bool is_refused = false;
	try {
		ledger.declare(operation);
	} catch (const std::logic_error&) {
		is_refused = true;
	}
	CHECK(is_refused);
}

TEST(chains_not_counted_as_waiting, "チェーン: 規定時間で答えるので、待つ経路の数に入れない") {
	const runtime::TempDir dir("memoria-chains");
	const Service service(dir.path(), report_operation(), [](Step&, chains::Work&) { return Json::object(); });
	constexpr http::RouteName kSlow[] = { { "POST", "/api/reports/{name}" } };
	const http::Routes limited = http::limit_waiting(service.table, kSlow, 0);
	portus::RequestContext ctx;
	ctx.params = Json::object({ { "name", "a" } });
	const portus::RouteDef& route = limited.back();
	CHECK_EQ(route.handler(ctx).status, 503);
	ctx.body = Service::start_body(kChainA);
	CHECK_EQ(route.handler(ctx).status, 200);
}

namespace {

class Messages {
public:
	void add(const std::string& text) {
		{
			const std::lock_guard lock(mutex_);
			texts_.push_back(text);
		}
		changed_.notify_all();
	}
	//is_wanted に当たるものが届くまで待つ。届かなければ null
	Json wait(const std::function<bool(const Json&)>& is_wanted) {
		std::unique_lock lock(mutex_);
		Json found;
		changed_.wait_for(lock, std::chrono::seconds(10), [&] {
			for (const std::string& text : texts_) {
				const Json message = Json::parse(text);
				if (is_wanted(message)) found = message;
			}
			return !found.is_null();
		});
		return found;
	}

private:
	std::mutex mutex_;
	std::condition_variable changed_;
	std::vector<std::string> texts_;
};

bool is_type(const Json& message, std::string_view type) {
	return message.at("type").as_string() == type;
}

}

TEST(chains_screen, "チェーン: 位置の配信と同じ WebSocket で続きが届き、知らない種別の接続は切る") {
	const runtime::TempDir dir("memoria-chains");
	std::latch finish(1);
	Service service(dir.path(), report_operation(), [&](Step& step, chains::Work&) {
		step.run({ .name = "write" }, [&](Step&) { finish.wait(); });
		return Json::object({ { "text", "done" } });
	});
	locations::LiveFeed feed;
	portus::LoopThread thread;
	std::unique_ptr<portus::HttpServer> server;
	int port = 0;
	portus::HttpServerOptions options;
	options.websocket_upgrade = chains::share_socket(feed.upgrade_options(), service.ledger);
	thread.loop().dispatch_sync([&] {
		server = std::make_unique<portus::HttpServer>(thread.loop(), std::move(options));
		port = server->listen(0);
	});
	Messages messages;
	std::shared_ptr<portus::WebSocket> client;
	thread.loop().dispatch_sync([&] {
		client = portus::connect_websocket(thread.loop(), "ws://127.0.0.1:" + std::to_string(port) + "/ws/locations");
		client->on_message = [&](std::string_view text, bool) { messages.add(std::string(text)); };
		client->on_close = [&](int code, std::string_view) { messages.add(Json::object({ { "type", "closed" }, { "code", code } }).dump()); };
	});
	CHECK(!messages.wait([](const Json& message) { return is_type(message, "hello"); }).is_null());

	const Json pending = service.start(kChainA);
	const auto request = [](const char* type, int id, const std::string& more) {
		return std::string(R"({"type":")") + type + R"(","requestId":)" + std::to_string(id) + R"(,"chain":")" + kChainA + R"(","call":"1")" + more + "}";
	};
	client->send(request("chain.read", 1, R"(,"afterSeq":)" + std::to_string(static_cast<int>(pending.at("seq").as_number()))));
	CHECK(!messages.wait([](const Json& message) { return is_type(message, "chain.response") && message.at("requestId").as_number() == 1; }).is_null());
	finish.count_down();
	const Json push = messages.wait([](const Json& message) { return is_type(message, "chain.push") && message.at("envelope").at("chainState").as_string() == "succeeded"; });
	CHECK_STR(push.at("envelope").at("data").at("text").as_string(), "done");

	client->send(request("chain.cancel", 1, R"(,"cancelId":"stop-1","reason":"user")"));
	const Json cancelled = messages.wait([](const Json& message) { return is_type(message, "chain.response") && message.at("cancel").is_object(); });
	CHECK_STR(cancelled.at("cancel").at("disposition").as_string(), "already-terminal");
	client->send(R"({"type":"chain.start","requestId":2})");
	CHECK_EQ(messages.wait([](const Json& message) { return is_type(message, "closed"); }).at("code").as_number(), 1008.0);
	CHECK(eventually([&] { return feed.client_count() == 0; }));

	server->close();
	thread.loop().dispatch_sync([&] { server.reset(); });
	service.ledger.request_stop();
	service.ledger.join();
}

TEST(chain_side_by_side, "チェーン: 並べて進める仕事は決めた本数までで、1 つが投げれば残りは始めない") {
	std::atomic<int> running = 0;
	std::atomic<int> most = 0;
	std::atomic<int> sum = 0;
	chains::side_by_side(20, 3, [&](std::size_t i) {
		const int now = ++running;
		int seen = most;
		while (now > seen && !most.compare_exchange_weak(seen, now)) {}
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
		sum += static_cast<int>(i);
		--running;
	});
	CHECK_EQ(sum.load(), 190);
	CHECK(most <= 3);

	std::string order;
	chains::side_by_side(3, 1, [&](std::size_t i) { order += std::to_string(i); });
	CHECK_STR(order, "012");

	std::atomic<int> begun = 0;
	bool is_stopped = false;
	try {
		chains::side_by_side(100, 2, [&](std::size_t) {
			++begun;
			throw runtime::Stopped{};
		});
	} catch (const runtime::Stopped&) {
		is_stopped = true;
	}
	CHECK(is_stopped && begun <= 2);
}
