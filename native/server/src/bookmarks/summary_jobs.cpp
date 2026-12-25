// Domain: memo-and-diary
#include "bookmarks/summary_jobs.hpp"

#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "bookmarks/saver.hpp"
#include "bookmarks/summarize.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm/text_summary.hpp"

namespace memoria::server::bookmarks {

using portus::Json;

namespace {

constexpr std::size_t kMaxError = 500;

const chains::Part kText{ .name = "text", .failure = "storage-failed" };
const chains::Part kSummary{ .name = "summary", .failure = "llm-failed", .after = "text", .effect = portus::UnitEffect::committed };

SummarySource read_source(const SummaryDeps& deps, const Json& bookmark, chains::Step& unit) {
	const std::string& file = bookmark.at("html_path").as_string();
	if (!deps.files.exists(file)) throw chains::Failure("page-missing", false, "html file missing");
	const std::optional<std::string> html = deps.files.read(file);
	if (!html) throw chains::Failure("page-missing", false, "html file unreadable");
	std::string text = page_text(*html);
	unit.result(Json::object({ { "characters", portus::utf16_length(text) } }));
	return { bookmark.at("url").as_string(), bookmark.at("title").as_string(), std::move(text) };
}

Json write_summary(const SummaryDeps& deps, double id, const SummarySource& source, chains::Step& unit) {
	const Summary summary = [&] {
		try {
			return summarize(deps.llm, source, unit.stop());
		} catch (const llm::BudgetExhausted& error) {
			throw chains::Failure("llm-budget", true, error.what());
		}
	}();
	deps.database.with([&](db::Database& db) { save_summary(db, id, summary); });
	Json categories = Json::array();
	for (const std::string& category : summary.categories) categories.push_back(category);
	unit.result(Json::object({ { "summary", summary.text }, { "categories", categories } }));
	return Json::object({ { "id", id }, { "summary", summary.text }, { "categories", std::move(categories) } });
}

Json make_summary(const SummaryDeps& deps, double id, chains::Step& step) {
	const Json bookmark = deps.database.with([&](db::Database& db) { return find(db, id); });
	if (bookmark.is_null()) throw std::runtime_error("bookmark not found");
	step.plan(kText);
	step.plan(kSummary);
	try {
		const SummarySource source = step.run(kText, [&](chains::Step& unit) { return read_source(deps, bookmark, unit); });
		Json made = step.run(kSummary, [&](chains::Step& unit) { return write_summary(deps, id, source, unit); });
		if (deps.on_done) deps.on_done(bookmark.at("title").as_string());
		return made;
	} catch (const std::exception& error) {
		deps.database.with([&](db::Database& db) { fail_summary(db, id, js::slice_units(error.what(), kMaxError)); });
		throw;
	} catch (const runtime::Stopped&) {
		if (step.is_cancelled()) deps.database.with([&](db::Database& db) { cancel_summary(db, id); });		//次の起動で積み直さない
		throw;
	}
}

}

void enqueue_summary(const SummaryDeps& deps, double id) {
	enqueue_summary(deps, id, deps.chains.open(kSummaryLane, js::to_string(Json(id))));
}

void enqueue_summary(const SummaryDeps& deps, double id, const chains::WorkPtr& work) {
	const Json bookmark = deps.database.with([&](db::Database& db) { return find(db, id); });
	deps.queue.enqueue(Json::object({
		{ "kind", "summary" }, { "bookmarkId", id },
		{ "title", bookmark.is_null() ? Json("id=" + js::to_string(Json(id))) : bookmark.at("title") },
		{ "url", bookmark.is_null() ? Json("") : bookmark.at("url") },
	}), [deps, id, work] {
		work->run([&](chains::Step& step) { return make_summary(deps, id, step); });
	});
}

std::size_t enqueue_pending_summaries(const SummaryDeps& deps) {
	if (!is_summary_automatic(deps.database)) {
		deps.database.with(skip_pending_summaries);
		return 0;
	}
	const std::vector<double> ids = deps.database.with(list_pending);
	for (const double id : ids) enqueue_summary(deps, id);
	return ids.size();
}

}
