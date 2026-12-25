// Domain: web-frontend
#include "ui/late_answers.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <optional>
#include <utility>

#include <portus/id.hpp>
#include <portus/json.hpp>

#include "error_log/routes.hpp"
#include "http/middleware.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui {

using portus::Reply;
using portus::RequestContext;
using Clock = std::chrono::steady_clock;

namespace {

constexpr std::chrono::milliseconds kPatience{ 1000 };
constexpr std::chrono::minutes kKept{ 10 };		//取りに来ない答え (閉じた画面の分) を残す時間
constexpr int kAccepted = 202;
constexpr int kNotFound = 404;
constexpr int kStopping = 503;
constexpr const char* kLane = "ui-answer";

const chains::Operation kAnswer{ .number = 0x10f0, .root = kLane, .timeout_ms = 7'600'000, .lane = kLane, .is_same_machine_only = true };

Reply page(const Html& body, int status) {
	Reply reply(status, html(R"(<!doctype html><html lang="ja"><head><meta charset="utf-8"><title>Memoria</title></head><body>{}</body></html>)", body).str(), { { "content-type", "text/html; charset=utf-8" } });
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

Reply failure(const char* reason, int status) {
	return page(html(R"(<p id="failure">{}</p>)", reason), status);
}

}

struct LateAnswers::Late {
	explicit Late(const RequestContext& from) : ctx(from) { ctx.disconnected = nullptr; }		//頼んだ接続は、答えより先に離れる

	RequestContext ctx;
	std::promise<Reply> promise;
	std::shared_future<Reply> reply = promise.get_future().share();
	std::atomic<Clock::time_point> done_at = Clock::time_point::max();

	[[nodiscard]] bool is_done(std::chrono::milliseconds patience = {}) const { return reply.wait_for(patience) == std::future_status::ready; }

	//失敗の記録は、答えを渡すときの要求で残る。元の番地で残し、もう残したものは重ねない
	[[nodiscard]] Reply hand_over(RequestContext& to) const {
		to.method = ctx.method;
		to.path = ctx.path;
		to.state = ctx.state;
		try {
			return reply.get();
		} catch (const std::future_error&) {
			return failure("Memoria を終わらせているところです", kStopping);		//始める前に捨てられた
		}
	}
};

LateAnswers::LateAnswers(chains::Ledger& ledger) : ledger_(ledger) {
	ledger_.declare(kAnswer);
}

Reply LateAnswers::give(RequestContext& ctx, const Answer& answer) {
	const auto late = std::make_shared<Late>(ctx);
	const std::string id = portus::uuidv4();
	{
		const std::lock_guard lock(mutex_);
		forget_old();
		waiting_.emplace(id, late);
	}
	ledger_.run_in_background(ledger_.open(kLane, id), [late, answer](chains::Step&) {
		Reply reply = http::exceptions_to_500(late->ctx, [&] { return answer(late->ctx); });
		late->done_at = Clock::now();
		late->promise.set_value(std::move(reply));
		return portus::Json::object({});
	});
	if (!late->is_done(kPatience)) return not_yet(id);
	{
		const std::lock_guard lock(mutex_);
		waiting_.erase(id);
	}
	return late->hand_over(ctx);
}

Reply LateAnswers::take(RequestContext& ctx) {
	const std::string id = http::text_param(ctx, "id");
	std::shared_ptr<Late> late;
	{
		const std::lock_guard lock(mutex_);
		const auto found = waiting_.find(id);
		if (found == waiting_.end()) return failure("この答えは、もう残っていません", kNotFound);
		late = found->second;
		if (late->is_done()) waiting_.erase(found);
	}
	return late->is_done() ? late->hand_over(ctx) : not_yet(id);
}

Reply LateAnswers::not_yet(const std::string& id) const {
	const std::optional<portus::ChainKey> chain = ledger_.watch(true, kLane, id);
	return page(html(R"(<p id="late" data-chain="{}" data-from="{}">続きを待っています…</p>)", chain ? chain->chain + "/" + chain->call : "", "/ui/answers/" + id), kAccepted);
}

void LateAnswers::forget_old() {
	const Clock::time_point now = Clock::now();
	std::erase_if(waiting_, [&](const auto& item) {
		const Clock::time_point done_at = item.second->done_at;
		return done_at < now && now - done_at > kKept;
	});
}

}
