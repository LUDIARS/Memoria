// Domain: task-management
//要求と応答は native/parity/cases/tasks.mjs で Node 版と比べる。ここは、時計で動くもの・並べ方・知らせの中身
#include "tasks/actio_tasks.hpp"

#include <map>
#include <memory>

#include "canned_server.hpp"
#include "goals/evaluations.hpp"
#include "js/date_parse.hpp"
#include "js/text.hpp"
#include "memory_db.hpp"
#include "notifications/routes.hpp"
#include "settings/store.hpp"
#include "tasks/reminder.hpp"
#include "tasks/select.hpp"
#include "tasks/task_row.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;
using testing_support::scalar_text;

namespace {

constexpr const char* kSecret = "very-secret-token";

std::int64_t at(const char* local) {
	return js::parse_date(local).value();
}

std::string answer(const Json& body, const char* status = "200 OK") {
	const std::string text = body.dump();
	return std::string("HTTP/1.1 ") + status + "\r\ncontent-type: application/json\r\nconnection: close\r\ncontent-length: " + std::to_string(text.size()) + "\r\n\r\n" + text;
}

Json actio_task(const std::string& id, const char* status) {
	return Json::object({ { "id", id }, { "title", "題名 " + id }, { "status", status }, { "kind", "task" }, { "createdAt", "2026-01-01" }, { "updatedAt", "2026-01-01" } });
}

std::string answer_list(std::vector<Json> tasks) {
	return answer(Json::object({ { "tasks", Json(std::move(tasks)) } }));
}

EnvLookup environment(int port) {
	return [port](const char* name) -> std::optional<std::string> {
		if (std::string_view(name) == "ACTIO_URL") return "http://127.0.0.1:" + std::to_string(port);
		if (std::string_view(name) == "ACTIO_API_TOKEN") return kSecret;
		return std::nullopt;
	};
}

db::Database new_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

struct Fixture {
	explicit Fixture(std::vector<std::string> answers) : actio(std::move(answers)), database(new_db()), tasks(database, environment(actio.port()), nullptr) {}

	std::string setting(const std::string& key) {
		return database.with([&](db::Database& db) { return scalar_text(db, "SELECT value FROM app_settings WHERE key = '" + key + "'"); });
	}

	testing_support::CannedServer actio;
	db::SharedDatabase database;
	tasks::ActioTasks tasks;
};

}

TEST(tasks_secret, "タスク: Actio に断られても、失敗の文に鍵と番地を入れない") {
	Fixture fixture({ answer(Json(), "401 Unauthorized") });
	std::string message;
	try {
		(void)fixture.tasks.list({});
	} catch (const std::exception& error) {
		message = error.what();
	}
	CHECK_STR(message, "Actio task API returned HTTP 401");
	CHECK(fixture.actio.requests().front().contains(std::string("Bearer ") + kSecret));
}

TEST(tasks_date_order, "タスク: 期日の並びは、文字コードではなく JS の localeCompare の順") {
	CHECK(tasks::compare_date_text("2026-01-05", "2026-01-05T09:00") < 0);
	CHECK(tasks::compare_date_text("T9:", "T90") < 0);		//文字コードの順なら逆になる
	CHECK(tasks::compare_date_text("00.5Z", "00+0") < 0);
	CHECK(tasks::compare_date_text("z", "Z") < 0);
	CHECK_EQ(tasks::compare_date_text("2026", "2026"), 0);
}

TEST(tasks_reminder, "タスクの知らせ: 決めた時刻に 1 日 1 度だけ") {
	Fixture fixture({ answer_list({ actio_task("a", "open"), actio_task("b", "open") }), answer_list({ actio_task("c", "in_progress") }) });
	std::vector<push::Notice> notices;
	tasks::Reminder reminder({ .database = fixture.database, .tasks = fixture.tasks, .notify = [&](const push::Notice& notice) { notices.push_back(notice); }, .stop = nullptr, .log = {} });
	reminder.run_at(at("2026-01-02T06:01:00"));
	CHECK(notices.empty());
	reminder.run_at(at("2026-01-02T06:00:30"));
	reminder.run_at(at("2026-01-02T06:00:59"));
	CHECK_EQ(notices.size(), std::size_t{ 1 });
	CHECK_STR(notices.front().title, "📋 本日のタスクリマインド");
	CHECK_STR(notices.front().body, "todo: 2 件, 進行中: 1 件\n・題名 a\n・題名 b\n・題名 c");
	CHECK_STR(fixture.setting("tasks.reminder.last_sent_date"), js::iso_string(static_cast<double>(at("2026-01-02T06:00:30"))).substr(0, 10));
}

TEST(tasks_reminder_text, "タスクの知らせ: 題名は 5 件まで、50 文字まで") {
	std::vector<Json> tasks(7, Json::object({ { "status", "todo" }, { "title", std::string(60, 'x') } }));
	const std::string line = "・" + std::string(50, 'x') + "\n";
	CHECK_STR(tasks::reminder_text(tasks), "todo: 7 件, 進行中: 0 件\n" + line + line + line + line + line + "…他 2 件");
}

TEST(tasks_reminder_unreachable, "タスクの知らせ: Actio に届かなければ、送った印を付けない") {
	Fixture fixture({ answer(Json(), "503 Service Unavailable") });
	tasks::Reminder reminder({ .database = fixture.database, .tasks = fixture.tasks, .notify = [](const push::Notice&) {}, .stop = nullptr, .log = {} });
	CHECK_THROWS(reminder.run_at(at("2026-01-02T06:00:00")));
	CHECK_STR(fixture.setting("tasks.reminder.last_sent_date"), "(no row)");
}

TEST(goals_daily, "目標の記録: 7 時ちょうどの 1 分に、1 日 1 行ずつ残す") {
	db::SharedDatabase database(new_db());
	int asked = 0;
	const goals::GoalSource source{ .goals = [&] { ++asked; return std::vector<Json>{ Json::object({ { "id", 5 }, { "status", "doing" } }) }; }, .everything = {} };
	goals::DailyEvaluation evaluation(database, source, {});
	evaluation.run_at(at("2026-01-02T06:59:59"));
	evaluation.run_at(at("2026-01-02T07:01:00"));
	CHECK_EQ(asked, 0);
	evaluation.run_at(at("2026-01-02T07:00:00"));
	evaluation.run_at(at("2026-01-02T07:00:59"));
	CHECK_EQ(asked, 1);
	database.with([](db::Database& db) {
		CHECK_STR(scalar_text(db, "SELECT group_concat(goal_id || ' ' || date || ' ' || status) FROM goal_eval_logs"), "5 2026-01-02 doing");
		CHECK_STR(scalar_text(db, "SELECT value FROM app_settings WHERE key = 'goals.eval.last_date'"), "2026-01-02");
	});
}

TEST(notification_payload, "ほかのサービスからの知らせ: 端末へ渡す中身") {
	const auto payload = [](const char* text) { return std::get<Json>(notifications::payload_of(Json::parse(text))).dump(); };
	CHECK_STR(payload(R"({"title":" 完了 ","source":"actio","event":"task.completed","task_id":"t1"})"),
		R"({"title":"完了","body":"","url":"/","tag":"actio:task.completed:t1","icon":"/icon-192.svg","source":"actio","event":"task.completed","task_id":"t1"})");
	CHECK_STR(payload(R"({"title":"x","body":" b ","url":"/tasks","tag":"custom","source":"actio"})"),
		R"({"title":"x","body":" b ","url":"/tasks","tag":"custom","icon":"/icon-192.svg","source":"actio","event":null,"task_id":null})");
}

TEST(notification_once, "ほかのサービスからの知らせ: 同じ request_id の出し直しは、送れなかったときだけ受け付ける") {
	notifications::SeenRequests seen(2);
	CHECK(seen.add("a"));
	CHECK(!seen.add("a"));
	seen.forget("a");
	CHECK(seen.add("a"));
	CHECK(seen.add("b"));
	CHECK(seen.add("c"));
	CHECK(!seen.add("b"));
	CHECK(seen.add("a"));		//古いものから忘れる
}

TEST(js_last_units, "slice(-n): 絵文字の途中に当たれば、その絵文字ごと落とす") {
	CHECK_STR(js::last_units("あ😀い", 3), "😀い");
	CHECK_STR(js::last_units("あ😀い", 2), "い");
	CHECK_STR(js::last_units("あ", 9), "あ");
	CHECK_STR(js::last_units("", 1), "");
}

TEST(tasks_filter, "知らせに載せるタスク: 分類と締切の条件") {
	const auto filter = [](const char* text) { return tasks::filter_from(Json::parse(text)); };
	const auto task = [](Json due_at, Json category = nullptr) { return Json::object({ { "due_at", std::move(due_at) }, { "category", std::move(category) } }); };
	constexpr std::int64_t kNow = 1'767'600'000'000;		//2026-01-05T08:00:00Z
	CHECK(tasks::matches(task("2026-01-05T07:00:00Z"), {}, kNow));
	CHECK(!tasks::matches(task("2026-01-07T08:00:00Z"), {}, kNow));
	CHECK(!tasks::matches(task(nullptr), {}, kNow));
	CHECK(!tasks::matches(task("読めない"), {}, kNow));
	const tasks::Filter work = filter(R"({"categories":[" 開発 ",5,""],"deadline":"all"})");
	CHECK_EQ(work.categories.size(), 1u);
	CHECK(tasks::matches(task(nullptr, "学習, 開発"), work, kNow));
	CHECK(!tasks::matches(task(nullptr, "開発部"), work, kNow));
	CHECK(!tasks::matches(task(nullptr), work, kNow));
	CHECK_STR(filter("null").categories.front(), "all");
	CHECK(filter(R"({"deadline":"x"})").deadline == tasks::Deadline::due_today_or_overdue);
}
