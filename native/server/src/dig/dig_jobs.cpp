// Domain: feed-ingestion
#include "dig/dig_jobs.hpp"

#include <exception>
#include <utility>
#include <vector>

#include "dig/prompt.hpp"
#include "dig/reply.hpp"
#include "dig/store.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::dig {

using portus::Json;

namespace {

constexpr int kPreviewTimeoutMs = 90'000;
constexpr int kResearchTimeoutMs = 600'000;
constexpr std::size_t kSearchWorkers = 2;
constexpr std::size_t kPreviewWorkers = 2;		//下見が長引いて、次のディグの下見と重なることがある
constexpr std::size_t kMaxWaiting = 64;
constexpr std::size_t kNoticeQueryUnits = 40;

std::vector<std::string> web_tools() {
	return { "WebSearch", "WebFetch" };
}

push::Notice done_notice(double id, const std::string& query, const std::optional<std::string>& theme) {
	const std::string number = js::to_string(Json(id));
	return {
		.title = "🔍 ディグ完了: " + js::slice_units(query, kNoticeQueryUnits),
		.body = theme ? "テーマ: " + *theme : "AI 分析が出揃いました",
		.tag = "memoria-dig-" + number,
		.url = "/?tab=dig&dig=" + number,
	};
}

std::string label_of(double id) {
	return "[dig#" + js::to_string(Json(id)) + "] ";
}

}

DigJobs::DigJobs(DigDeps deps) : deps_(std::move(deps)), searches_(kSearchWorkers, kMaxWaiting), previews_(kPreviewWorkers, kMaxWaiting) {}

void DigJobs::enqueue(double id, const std::string& query, const std::string& engine, const std::optional<std::string>& theme) {
	run_beside(searches_, id, "raw serp", [this, id, query, engine] {
		const Json found = search_web(query, engine, deps_.sites, deps_.stop);
		if (!found.is_null()) deps_.database.with([&](db::Database& db) { save_search(db, id, found); });
	});
	Json meta = Json::object({ { "kind", "dig" }, { "sessionId", id }, { "title", theme ? "[" + *theme + "] " + query : query }, { "search_engine", engine } });
	deps_.queue.enqueue(std::move(meta), [this, id, query, engine, theme] { research(id, query, engine, theme); });
}

void DigJobs::research(double id, const std::string& query, const std::string& engine, const std::optional<std::string>& theme) {
	std::optional<Theme> known;
	if (theme) known = Theme{ *theme, deps_.database.with([&](db::Database& db) { return theme_context(db, *theme); }) };

	run_beside(previews_, id, "preview", [this, id, query, engine] {
		const Json preview = read_preview(deps_.llm.run({
			.task = llm::Task::dig_preview, .prompt = preview_prompt(query, engine), .tools = web_tools(), .timeout_ms = kPreviewTimeoutMs,
		}));
		deps_.database.with([&](db::Database& db) { save_preview(db, id, preview); });
	});
	try {
		const Json result = read_research(deps_.llm.run({
			.task = llm::Task::dig, .prompt = research_prompt(query, engine, known), .tools = web_tools(), .timeout_ms = kResearchTimeoutMs,
		}));
		deps_.database.with([&](db::Database& db) { save_research(db, id, result); });
		deps_.notify(done_notice(id, query, theme));
	} catch (const std::exception& error) {
		deps_.database.with([&](db::Database& db) { fail(db, id, error.what()); });
		throw;
	}
}

void DigJobs::run_beside(portus::ThreadPool& workers, double id, const char* what, std::function<void()> work) {
	const bool is_accepted = workers.submit([log = deps_.log, label = label_of(id) + what, work = std::move(work)] {
		try {
			work();
		} catch (const std::exception& error) {
			log.warn(label + " failed: " + error.what());
		} catch (const runtime::Stopped&) {
			log.debug(label + " stopped");
		}
	});
	if (!is_accepted) deps_.log.warn(label_of(id) + what + " skipped: too many waiting");
}

}
