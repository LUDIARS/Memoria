// Domain: ai-hub
//Concordia への委託を追う側。相手は、その場で答えを決める偽物 (運ぶ部品は service_link_test.cpp)
#include "agents/delegations.hpp"

#include <chrono>
#include <concepts>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "agents/run_log.hpp"
#include "agents/store.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using agents::Delegation;
using agents::DelegationAnswer;
using agents::DelegationRefusal;
using agents::Submission;
using portus::Json;

namespace {

template <std::invocable F>
bool eventually(F&& is_done) {
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
	while (!is_done()) {
		if (std::chrono::steady_clock::now() > deadline) return false;
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	return true;
}

//同じ request_key なら同じ委託を返す Concordia
class FakeConcordia {
public:
	DelegationAnswer submit(const Submission& submission) {
		const std::lock_guard lock(mutex_);
		submissions.push_back(submission);
		if (!failures.empty()) {
			DelegationAnswer answer = failures.front();
			failures.erase(failures.begin());
			return answer;
		}
		return { .delegation = now };
	}
	DelegationAnswer withdraw() {
		const std::lock_guard lock(mutex_);
		const bool is_waiting = now.state == "awaiting-approval";
		if (is_waiting) now.state = "withdrawn";
		return { .delegation = now, .is_withdrawn = is_waiting };
	}
	std::uint64_t watch(agents::DelegationWatcher watcher) {
		const std::lock_guard lock(mutex_);
		watcher.changed(now);
		watchers_.push_back(std::move(watcher));
		return watchers_.size();
	}
	void move_to(Delegation next) {
		const std::lock_guard lock(mutex_);
		now = std::move(next);
		if (!watchers_.empty()) watchers_.back().changed(now);
	}
	void end_watch(const std::optional<DelegationRefusal>& refusal = std::nullopt) {
		const std::lock_guard lock(mutex_);
		watchers_.back().ended(refusal);
	}
	std::size_t watch_count() {
		const std::lock_guard lock(mutex_);
		return watchers_.size();
	}
	std::vector<Submission> submitted() {
		const std::lock_guard lock(mutex_);
		return submissions;
	}

	std::vector<DelegationAnswer> failures;		//初めの何回かの submit の答え
	Delegation now{ .id = "d-1", .state = "awaiting-approval" };

private:
	std::mutex mutex_;
	std::vector<Submission> submissions;
	std::vector<agents::DelegationWatcher> watchers_;
};

class FakeApi : public agents::DelegationApi {
public:
	explicit FakeApi(FakeConcordia& concordia) : concordia_(concordia) {}
	DelegationAnswer submit(const Submission& submission) override { return concordia_.submit(submission); }
	DelegationAnswer withdraw(const std::string&) override { return concordia_.withdraw(); }
	std::uint64_t watch(const std::string&, agents::DelegationWatcher watcher) override { return concordia_.watch(std::move(watcher)); }
	void forget(std::uint64_t) override {}
	void stop() override {}

private:
	FakeConcordia& concordia_;
};

struct Desk {
	Desk() { open(); }

	void open() {
		delegations = std::make_unique<agents::Delegations>(agents::DelegationDeps{
			.database = database, .data_dir = dir.path(),
			.record = [this](db::Database&, const activity::NewEvent& event) { notes += event.kind + ":" + event.content.value_or("") + "|"; },
			.api = std::make_unique<FakeApi>(concordia), .log = {}, .first_retry = std::chrono::milliseconds(2), .longest_retry = std::chrono::milliseconds(10),
		});
	}
	static Json task(const std::string& details = "詳しい説明") { return Json::object({ { "id", 7 }, { "title", "作業\nする" }, { "details", details } }); }
	static Json project() { return Json::object({ { "id", 3 }, { "name", "Memoria" }, { "path", "/work/memoria" }, { "rules", "- 決まり" } }); }

	Json start() const { return delegations->start(task(), project()); }
	Json row() {
		return database.with([](db::Database& db) { return agents::find_run(db, 1); });
	}
	bool becomes(const std::string& status) {
		return eventually([&] { return row().at("status").as_string() == status; });
	}
	bool says(const std::string& words) {
		return eventually([&] { return row().at("summary").as_string().contains(words); });
	}

	runtime::TempDir dir{ "memoria-delegation-test" };
	db::SharedDatabase database{ filled() };
	std::string notes;
	FakeConcordia concordia;
	std::unique_ptr<agents::Delegations> delegations;

private:
	static db::Database filled() {
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		return db;
	}
};

DelegationAnswer refused(std::uint16_t code, bool is_retryable = false) {
	return { .refusal = DelegationRefusal{ code, is_retryable, "理由" } };
}

}

TEST(delegation_done, "委託: 承認を待ち、作業の様子を写し、終わりと結果を行に残す") {
	Desk desk;
	const Json row = desk.start();
	CHECK_STR(row.at("status").as_string(), "pending");
	CHECK_STR(row.at("mode").as_string(), "delegation");
	CHECK(desk.says("承認を待っています"));
	CHECK_STR(desk.row().at("concordia_session_id").as_string(), "d-1");
	CHECK(eventually([&] { return desk.concordia.watch_count() == 1; }));
	desk.concordia.move_to({ .id = "d-1", .state = "running" });
	CHECK(desk.becomes("running"));
	desk.concordia.move_to({ .id = "d-1", .state = "done", .summary = "3 か所を直した", .result_url = "https://example.test/pr/1" });
	CHECK(desk.becomes("done"));
	CHECK_STR(desk.row().at("summary").as_string(), "3 か所を直した\nhttps://example.test/pr/1");
	CHECK(desk.row().at("finished_at").is_string());
	CHECK(eventually([&] { return !desk.delegations->is_following(1); }));
	desk.delegations->stop();
	CHECK_STR(desk.notes, "task_updated:[AI委託/Concordia] 作業 する|task_done:[AI実装完了] 作業 する|");
	const std::string log = agents::read_log(desk.dir.path(), desk.row().at("log_path").as_string(), 0);
	CHECK(log.contains("submitted: d-1") && log.contains("running") && log.contains("3 か所を直した"));
}

TEST(delegation_retry, "委託: 届かない間は、同じ頼みを送り直す") {
	Desk desk;
	desk.concordia.failures = { { .failure = "x", .may_have_arrived = false }, { .failure = "y" }, refused(0x0c05, true) };
	(void)desk.start();
	CHECK(desk.says("承認を待っています"));
	const std::vector<Submission> sent = desk.concordia.submitted();
	CHECK_EQ(sent.size(), std::size_t{ 4 });
	for (const Submission& submission : sent) CHECK_STR(agents::to_json(submission).dump(), agents::to_json(sent.front()).dump());
	CHECK_STR(sent.front().project, "Memoria");
	CHECK_STR(sent.front().title, "作業 する");
	CHECK_STR(sent.front().reference, "agent-run:1");
	CHECK(sent.front().body.contains("詳しい説明") && sent.front().body.contains("- 決まり"));
}

TEST(delegation_refused, "委託: やり直しても変わらない断りは、理由を付けて失敗にする") {
	Desk desk;
	desk.concordia.failures = { refused(agents::kProjectUnregistered) };
	(void)desk.start();
	CHECK(desk.becomes("failed"));
	CHECK(desk.row().at("summary").as_string().starts_with("「Memoria」は Concordia に登録されていません"));
}

TEST(delegation_resumed, "委託: 本体が止まっても、次の起動で続きから追う") {
	Desk desk;
	(void)desk.start();
	CHECK(eventually([&] { return desk.concordia.watch_count() == 1; }));
	desk.delegations->stop();
	CHECK_EQ(desk.database.with([](db::Database& db) { return agents::settle_interrupted_runs(db, "2026-01-01T00:00:00.000Z"); }), std::size_t{ 0 });
	CHECK_STR(desk.row().at("status").as_string(), "pending");
	desk.concordia.move_to({ .id = "d-1", .state = "failed", .reason = "試験が通らない", .summary = "試験が通らない" });
	desk.open();
	CHECK_EQ(desk.delegations->resume(), std::size_t{ 1 });
	CHECK(desk.becomes("failed"));
	CHECK_STR(desk.row().at("summary").as_string(), "作業が失敗しました\n試験が通らない");
	CHECK_EQ(desk.concordia.submitted().size(), std::size_t{ 1 });
}

TEST(delegation_resumed_unsent, "委託: 番号を控える前に止まったら、次の起動で同じ頼みを送り直す") {
	Desk desk;
	desk.concordia.failures.assign(1000, { .failure = "x" });
	(void)desk.start();
	CHECK(eventually([&] { return !desk.concordia.submitted().empty(); }));
	desk.delegations->stop();
	const Submission before = desk.concordia.submitted().front();
	desk.concordia.failures.clear();
	desk.open();
	CHECK_EQ(desk.delegations->resume(), std::size_t{ 1 });
	CHECK(desk.says("承認を待っています"));
	CHECK_STR(agents::to_json(desk.concordia.submitted().back()).dump(), agents::to_json(before).dump());
}

TEST(delegation_watch_again, "委託: 見守りが期限で終わっても、委託が終わるまで見守り直す") {
	Desk desk;
	(void)desk.start();
	CHECK(eventually([&] { return desk.concordia.watch_count() == 1; }));
	desk.concordia.end_watch();
	CHECK(eventually([&] { return desk.concordia.watch_count() == 2; }));
	CHECK_STR(desk.row().at("status").as_string(), "pending");
	desk.concordia.end_watch(DelegationRefusal{ agents::kDelegationNotFound, false, "" });
	CHECK(desk.becomes("failed"));
}

TEST(delegation_cancel, "委託: 承認の前なら取り下げ、渡した後なら止められないと知らせる") {
	Desk desk;
	(void)desk.start();
	CHECK(eventually([&] { return desk.concordia.watch_count() == 1; }));
	CHECK(desk.delegations->cancel(1));
	CHECK(desk.becomes("cancelled"));
	CHECK(eventually([&] { return !desk.delegations->is_following(1); }));
	CHECK(!desk.delegations->cancel(1));

	Desk running;
	running.concordia.now.state = "running";
	(void)running.start();
	CHECK(running.becomes("running"));
	CHECK(running.delegations->cancel(1));
	CHECK(running.says("止められません"));
	CHECK_STR(running.row().at("status").as_string(), "running");
	running.concordia.move_to({ .id = "d-1", .state = "done", .summary = "済み" });
	CHECK(running.becomes("done"));
}

TEST(delegation_cancel_unsent, "委託: まだ届いていない頼みは、送らずに取りやめる") {
	Desk desk;
	desk.concordia.failures.assign(100000, { .failure = "x", .may_have_arrived = false });
	(void)desk.start();
	CHECK(eventually([&] { return !desk.concordia.submitted().empty(); }));
	CHECK(desk.delegations->cancel(1));
	CHECK(desk.becomes("cancelled"));
}

TEST(delegation_limits, "委託: 長すぎる文と、登録名にできない名前は、行を作る前に断る") {
	Desk desk;
	CHECK_THROWS(desk.delegations->start(Desk::task(std::string(7000, 'x')), Desk::project()));
	CHECK_THROWS(desk.delegations->start(Desk::task(), Json::object({ { "id", 3 }, { "name", std::string(101, 'x') }, { "path", "/x" } })));
	CHECK_THROWS(desk.delegations->start(Json::object({ { "id", 7 }, { "title", " \n" } }), Desk::project()));
	CHECK(desk.row().is_null());
}

TEST(delegation_shape, "委託: 形の合わない答えは読まず、知らない状態は終わっていないと読む") {
	CHECK(!agents::read_delegation(Json()).has_value());
	CHECK(!agents::read_delegation(Json::object({ { "id", 5 }, { "state", "done" } })).has_value());
	CHECK(!agents::read_delegation(Json::object({ { "id", "a" } })).has_value());
	const auto read = agents::read_delegation(Json::object({ { "id", "a" }, { "state", "paused" }, { "reason", nullptr }, { "result", nullptr } }));
	CHECK(read.has_value() && !agents::outlook_of(read->state).is_over);
}
