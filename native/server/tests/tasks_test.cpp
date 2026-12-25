// Domain: task-management
//要求と応答は native/parity/cases/tasks.mjs で Node 版と比べる。ここは、時計で動くもの・並べ方・知らせの中身
#include "tasks/actio_tasks.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <memory>

#include "canned_server.hpp"
#include "goals/evaluations.hpp"
#include "http/retry_key.hpp"
#include "js/date_parse.hpp"
#include "js/text.hpp"
#include "memory_db.hpp"
#include "notifications/routes.hpp"
#include "settings/store.hpp"
#include "tasks/reminder.hpp"
#include "tasks/routes.hpp"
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

TEST(tasks_address, "タスク: Actio の番地が無い・読めないときは、どちらなのかを短い理由に書く") {
	db::SharedDatabase database{ new_db() };
	const auto reason_with = [&](const char* address) {
		const tasks::ActioTasks unreachable(database, [address](const char* name) -> std::optional<std::string> {
			if (address && std::string_view(name) == "ACTIO_URL") return address;
			return std::nullopt;
		}, nullptr);
		try {
			(void)unreachable.list({});
		} catch (const tasks::ActioFailure& failure) {
			return failure.reason();
		}
		return std::string("(no failure)");
	};
	CHECK_STR(reason_with(nullptr), "Actio の番地 (ACTIO_URL) が設定されていません");
	CHECK_STR(reason_with("actio"), "Actio の番地 (ACTIO_URL) が正しくありません");
}

namespace {

//[from, to) の番号のタスクを 1 ページにする
std::string answer_page(int from, int to, const Json& next) {
	std::vector<Json> found;
	for (int i = from; i < to; ++i) {
		Json task = actio_task("t" + std::to_string(i), "open");
		task.set("description", "本文 " + std::to_string(i));
		found.push_back(std::move(task));
	}
	return answer(Json::object({ { "tasks", Json(std::move(found)) }, { "nextCursor", next } }));
}

}

TEST(tasks_all_pages, "タスク: Actio の一覧を最後のページまで、本文も付けて読む") {
	//読んでいる間に並びが動いて、99 番が次のページにも出る
	Fixture fixture({ answer_page(0, 100, "a+/="), answer_page(99, 200, "b"), answer_page(200, 250, Json()) });
	const std::vector<Json> found = fixture.tasks.list({ .kind = "all", .limit = tasks::kNoLimit });
	CHECK_EQ(found.size(), std::size_t{ 250 });
	CHECK(std::ranges::all_of(found, [](const Json& task) { return task.at("details").as_string().starts_with("本文 "); }));
	const std::vector<std::string> requests = fixture.actio.requests();
	CHECK_EQ(requests.size(), std::size_t{ 3 });
	CHECK(requests[0].starts_with("GET /api/tasks?kind=all&scope=owned&limit=500&include=description HTTP"));
	CHECK(requests[1].starts_with("GET /api/tasks?kind=all&scope=owned&limit=500&include=description&cursor=a%2B%2F%3D HTTP"));
}

TEST(tasks_broken_page, "タスク: 途中のページで失敗したら、読めた分だけを返さない") {
	Fixture fixture({ answer_page(0, 100, "a"), answer(Json(), "503 Service Unavailable") });
	CHECK_THROWS(fixture.tasks.list({ .limit = 10 }));
}

TEST(tasks_deadline, "タスク: 待てる時間が決まっていれば、答えない Actio をそこで諦める") {
	testing_support::CannedServer silent({ "" });
	db::SharedDatabase database(new_db());
	const auto started = std::chrono::steady_clock::now();
	const tasks::ActioTasks hurried(database, environment(silent.port()), nullptr, started + std::chrono::milliseconds(200));
	CHECK_THROWS(hurried.list({}));
	CHECK_THROWS(hurried.list({}));		//時間を使い切ったあとは、頼みに行かない
	CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(5));
	CHECK_EQ(silent.requests().size(), std::size_t{ 1 });
}

TEST(tasks_retried_create, "タスク: 同じ request_key で出し直しても、日記には 1 度だけ。失敗は 502 と短い理由") {
	const std::string created = answer(Json::object({ { "task", actio_task("a", "open") } }), "201 Created");
	Fixture fixture({ answer(Json(), "503 Service Unavailable"), created, created });
	std::size_t lines = 0;
	const http::Routes routes = tasks::routes({ .database = fixture.database, .tasks = fixture.tasks, .note_in_diary = [&](db::Database&, const std::string&, std::int64_t) { ++lines; }, .record = [](db::Database&, const activity::NewEvent&) {} });
	const auto route = std::ranges::find_if(routes, [](const portus::RouteDef& each) { return each.method == "POST" && each.path == "/api/tasks"; });
	const auto create = [&](const char* key) {
		portus::RequestContext ctx;
		ctx.body = Json::object({ { "title", "x" }, { "request_key", key } }).dump();
		return route->handler(ctx);
	};
	const portus::Reply failed = create("k:1");
	CHECK_EQ(failed.status, 502);
	CHECK_STR(failed.body, R"({"error":"Actio が 503 を返しました"})");
	CHECK_EQ(create("k:1").status, 201);
	CHECK_EQ(create("k:1").status, 201);
	CHECK_EQ(lines, std::size_t{ 1 });
	CHECK_EQ(create("鍵").status, 400);
	const std::vector<std::string> requests = fixture.actio.requests();
	CHECK_EQ(requests.size(), std::size_t{ 3 });
	CHECK(std::ranges::all_of(requests, [](const std::string& request) { return request.contains(R"("sourceRef":"k:1")"); }));
}

TEST(tasks_category_name, "タスク: 分類の名前の % を、2 度戻さない") {
	Fixture fixture({ answer(Json::object()), answer(Json::object({ { "items", Json::array() } })) });
	const http::Routes routes = tasks::routes({ .database = fixture.database, .tasks = fixture.tasks, .note_in_diary = {}, .record = {} });
	const auto route = std::ranges::find_if(routes, [](const portus::RouteDef& each) { return each.method == "DELETE" && each.path == "/api/tasks/categories/{name}"; });
	portus::RequestContext ctx;
	ctx.params = Json::object({ { "name", "50% %41" } });
	CHECK_EQ(route->handler(ctx).status, 200);
	CHECK(fixture.actio.requests().front().starts_with("DELETE /api/tasks/categories/50%25%20%2541 HTTP"));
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

TEST(goals_daily, "目標の記録: 7 時からの 10 分のうちに、1 日 1 行ずつ残す") {
	db::SharedDatabase database(new_db());
	int asked = 0;
	const goals::GoalSource source{ .goals = [&] { if (++asked == 1) throw std::runtime_error("no answer"); return std::vector<Json>{ Json::object({ { "id", 5 }, { "status", "doing" } }) }; }, .everything = {} };
	goals::DailyEvaluation evaluation(database, source, {});
	evaluation.run_at(at("2026-01-02T06:59:59"));
	evaluation.run_at(at("2026-01-02T07:10:00"));
	CHECK_EQ(asked, 0);
	CHECK_THROWS(evaluation.run_at(at("2026-01-02T07:00:00")));		//Actio に届かない間は、次の分にやり直す
	evaluation.run_at(at("2026-01-02T07:01:00"));
	evaluation.run_at(at("2026-01-02T07:02:00"));
	CHECK_EQ(asked, 2);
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
	http::SeenRequests seen(2);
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
