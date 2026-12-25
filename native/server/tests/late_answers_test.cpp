// Domain: web-frontend
//時間のかかる画面の答えを、後から渡す
#include <chrono>
#include <latch>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

#include <portus/http.hpp>
#include <portus/json.hpp>

#include "error_log/routes.hpp"
#include "http/reply.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"
#include "ui/late_answers.hpp"

using namespace memoria::server;
using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

struct Desk {
	Desk() { ledger.start(); }
	~Desk() {
		ledger.request_stop();
		ledger.join();
	}

	static RequestContext pressed() {
		RequestContext ctx;
		ctx.method = "POST";
		ctx.path = "/ui/things/run";
		ctx.body = "a=1";
		return ctx;
	}
	//案内にある番地へ、答えを取りに行く
	Reply take(const std::string& id, RequestContext& ctx) {
		ctx.method = "GET";
		ctx.path = "/ui/answers/" + id;
		ctx.params = Json::object({ { "id", id } });
		return late.take(ctx);
	}
	static std::string between(const std::string& text, const std::string& before, const std::string& after) {
		const std::size_t from = text.find(before);
		if (from == std::string::npos) return "";
		return text.substr(from + before.size(), text.find(after, from + before.size()) - from - before.size());
	}

	runtime::TempDir dir{ "memoria-late" };
	chains::Ledger ledger{ dir.path(), portus::Logger() };
	ui::LateAnswers late{ ledger };
};

}

TEST(late_answer_in_time, "後から渡す答え: 1 秒で終わればそのまま返し、失敗も同じ形で返す") {
	Desk desk;
	RequestContext ctx = Desk::pressed();
	CHECK_STR(desk.late.give(ctx, [](RequestContext& own) { return http::text_reply(own.body + own.path); }).body, "a=1/ui/things/run");
	CHECK_EQ(desk.late.give(ctx, [](RequestContext&) -> Reply { throw std::runtime_error("x"); }).status, 500);
}

TEST(late_answer, "後から渡す答え: 終わらなければ 202 と番号で手を離し、終わりはチェーンで分かり、答えは 1 度だけ渡す") {
	Desk desk;
	std::latch finish(1);
	RequestContext ctx = Desk::pressed();
	const Reply waiting = desk.late.give(ctx, [&](RequestContext& own) {
		finish.wait();
		own.state.set(std::string(error_log::kAlreadyRecorded), true);
		return http::text_reply("できた", 409);
	});
	CHECK_EQ(waiting.status, 202);
	const std::string chain = Desk::between(waiting.body, "data-chain=\"", "/1\"");
	const std::string id = Desk::between(waiting.body, "/ui/answers/", "\"");
	CHECK_EQ(chain.size(), std::size_t{ 36 });
	RequestContext early;
	CHECK_STR(Desk::between(desk.take(id, early).body, "data-chain=\"", "/1\""), chain);

	const auto state = [&] { return Json::parse(desk.ledger.read(true, { chain, "1", 0 }).body).at("chainState").as_string(); };
	CHECK_STR(state(), "pending");
	finish.count_down();
	for (int i = 0; i < 5000 && state() == "pending"; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
	CHECK_STR(state(), "succeeded");
	RequestContext taken;
	const Reply answer = desk.take(id, taken);
	CHECK_STR(std::to_string(answer.status) + answer.body, "409できた");
	//失敗の記録は、押した番地のものとして残る。もう残したものは重ねない
	CHECK_STR(taken.method + " " + taken.path, "POST /ui/things/run");
	CHECK(taken.state.at(error_log::kAlreadyRecorded).as_bool());
	RequestContext again;
	CHECK_EQ(desk.take(id, again).status, 404);
}
