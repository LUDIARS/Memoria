// Domain: feed-ingestion
#include "dig/dig_jobs.hpp"

#include <exception>
#include <future>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "dig/prompt.hpp"
#include "dig/reply.hpp"
#include "dig/store.hpp"
#include "jobs/queue_turn.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::dig {

using portus::Json;

namespace {

constexpr int kPreviewTimeoutMs = 90'000;
constexpr int kResearchTimeoutMs = 600'000;
constexpr std::size_t kNoticeQueryUnits = 40;

const chains::Part kSession{ .name = "session", .failure = "storage-failed", .effect = portus::UnitEffect::committed };
const chains::Part kSearchPage{ .name = "search-page", .failure = "search-unavailable" };
const chains::Part kPreview{ .name = "preview", .failure = "llm-failed" };
const chains::Part kResearch{ .name = "research", .failure = "llm-failed", .effect = portus::UnitEffect::committed };

std::vector<std::string> web_tools() {
	return { "WebSearch", "WebFetch" };
}

push::Notice done_notice(const Question& question) {
	const std::string number = js::to_string(Json(question.id));
	return {
		.title = "🔍 ディグ完了: " + js::slice_units(question.query, kNoticeQueryUnits),
		.body = question.theme ? "テーマ: " + *question.theme : "AI 分析が出揃いました",
		.tag = "memoria-dig-" + number,
		.url = "/?tab=dig&dig=" + number,
	};
}

Json or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

//1 回の調べもの
class Dig {
public:
	Dig(DigDeps deps, Question question, std::shared_ptr<jobs::QueueTurn> turn) : deps_(std::move(deps)), question_(std::move(question)), turn_(std::move(turn)) {}

	Json make(chains::Step& step) {
		step.run(kSession, [this](chains::Step& unit) { unit.result(Json::object({ { "id", question_.id }, { "theme", or_null(question_.theme) } })); });
		step.plan(kResearch);
		//例外で抜けるときも、破棄が 2 つの終わりを待つ
		const std::future<void> searching = std::async(std::launch::async, [&] { (void)step.attempt(kSearchPage, [this](chains::Step& unit) { search(unit); }); });
		const std::future<void> previewing = std::async(std::launch::async, [&] { (void)step.attempt(kPreview, [this](chains::Step& unit) { preview(unit); }); });
		try {
			turn_->run(step.stop(), [&] { step.run(kResearch, [this](chains::Step& unit) { research(unit); }); });
		} catch (const std::exception& error) {
			deps_.database.with([&](db::Database& db) { fail(db, question_.id, error.what()); });
			throw;
		} catch (const runtime::Stopped&) {
			if (step.is_cancelled()) deps_.database.with([&](db::Database& db) { fail(db, question_.id, "調査を取り消しました"); });
			throw;
		}
		return Json::object({
			{ "id", question_.id }, { "query", question_.query }, { "theme", or_null(question_.theme) }, { "summary", found_.at("summary") }, { "sources", found_.at("sources") },
		});
	}

private:
	void search(chains::Step& unit) const {
		const Json page = search_web(question_.query, question_.engine, deps_.sites, unit.stop());
		if (page.is_null()) throw std::runtime_error("no search page could be read");
		deps_.database.with([&](db::Database& db) { save_search(db, question_.id, page); });
		unit.result(Json::object({ { "engine", page.at("engine") }, { "results", page.at("results") } }));
	}

	void preview(chains::Step& unit) const {
		const Json seen = read_preview(ask(unit, llm::Task::dig_preview, preview_prompt(question_.query, question_.engine), kPreviewTimeoutMs));
		deps_.database.with([&](db::Database& db) { save_preview(db, question_.id, seen); });
		unit.result(Json::object({ { "aiOverview", seen.at("ai_overview") }, { "results", seen.at("results") } }));
	}

	void research(chains::Step& unit) {
		std::optional<Theme> known;
		if (question_.theme) known = Theme{ *question_.theme, deps_.database.with([&](db::Database& db) { return theme_context(db, *question_.theme); }) };
		found_ = read_research(ask(unit, llm::Task::dig, research_prompt(question_.query, question_.engine, known), kResearchTimeoutMs));
		deps_.database.with([&](db::Database& db) { save_research(db, question_.id, found_); });
		unit.result(Json::object({ { "summary", found_.at("summary") }, { "sources", found_.at("sources") } }));
		deps_.notify(done_notice(question_));
	}

	[[nodiscard]] std::string ask(const chains::Step& unit, llm::Task task, std::string prompt, int timeout_ms) const {
		return deps_.llm.run({ .task = task, .prompt = std::move(prompt), .tools = web_tools(), .timeout_ms = timeout_ms, .stop = unit.stop() });
	}

	DigDeps deps_;
	Question question_;
	std::shared_ptr<jobs::QueueTurn> turn_;
	Json found_;
};

}

void start_dig(const DigDeps& deps, const Question& question, const chains::WorkPtr& work) {
	const std::string title = question.theme ? "[" + *question.theme + "] " + question.query : question.query;
	const auto turn = std::make_shared<jobs::QueueTurn>(deps.queue, Json::object({
		{ "kind", "dig" }, { "sessionId", question.id }, { "title", title }, { "search_engine", question.engine },
	}));
	const auto dig = std::make_shared<Dig>(deps, question, turn);
	deps.chains.run_in_background(work, [dig](chains::Step& step) { return dig->make(step); });
}

}
