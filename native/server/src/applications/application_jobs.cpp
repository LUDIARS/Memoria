// Domain: activity-tracking
#include "applications/application_jobs.hpp"

#include <exception>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "js/text.hpp"

namespace memoria::server::applications {

using portus::Json;

namespace {

constexpr std::size_t kMaxError = 500;
constexpr int kMaxResumed = 20;		//起動のたびに LLM を呼びすぎないため。残りは次の起動が拾う

const chains::Part kJudge{ .name = "judge", .failure = "llm-failed" };
const chains::Part kSave{ .name = "save", .failure = "storage-failed", .after = "judge", .effect = portus::UnitEffect::committed };

//失敗を行に残してから投げ直す
template <class Judge>
void classify_row(const ApplicationDeps& deps, const std::string& name, Judge judge) {
	try {
		judge();
	} catch (const std::exception& error) {
		deps.database.with([&](db::Database& db) { save_failure(db, name, js::slice_units(error.what(), kMaxError)); });
		throw;
	}
}

Json classify_in_units(const ApplicationDeps& deps, const std::string& name, chains::Step& step) {
	step.plan(kJudge);
	step.plan(kSave);
	deps.database.with([&](db::Database& db) { insert_pending(db, name); });
	try {
		classify_row(deps, name, [&] {
			const Classification found = step.run(kJudge, [&](chains::Step& unit) {
				Classification out = classify({ .name = name, .recent_titles = {} }, deps.llm, unit.stop());
				unit.result(Json::object({ { "kind", out.kind }, { "name", out.name } }));
				return out;
			});
			step.run(kSave, [&](chains::Step&) { deps.database.with([&](db::Database& db) { save(db, name, found); }); });
		});
	} catch (const runtime::Stopped&) {
		if (step.is_cancelled()) deps.database.with([&](db::Database& db) { cancel_pending(db, name); });		//次の起動で積み直さない
		throw;
	}
	return deps.database.with([&](db::Database& db) { return find(db, name); });
}

void enqueue(const ApplicationDeps& deps, Process process) {
	Json meta = Json::object({ { "kind", "application" }, { "processName", process.name }, { "title", process.name } });
	deps.queue.enqueue(std::move(meta), [deps, process = std::move(process)] {
		try {
			classify_row(deps, process.name, [&] {
				const Classification found = classify(process, deps.llm, {});
				deps.database.with([&](db::Database& db) { save(db, process.name, found); });
			});
		} catch (const std::exception&) {
			//理由は行に残っているので、列の失敗には数えない
		}
	});
}

}

Json classify_now(const ApplicationDeps& deps, const std::string& process_name) {
	return deps.chains.run_here(kApplicationLane, process_name, [&](chains::Step& step) { return classify_in_units(deps, process_name, step); });
}

void start_classification(const ApplicationDeps& deps, const std::string& process_name, const chains::WorkPtr& work) {
	deps.chains.run_in_background(work, [deps, process_name](chains::Step& step) { return Json::object({ { "application", classify_in_units(deps, process_name, step) } }); });
}

void enqueue_new_application(const ApplicationDeps& deps, Process process) {
	process.name = std::string(portus::ecma_trim(process.name));
	if (process.name.empty()) return;
	const bool is_new = deps.database.with([&](db::Database& db) { return insert_pending(db, process.name); });
	if (is_new) enqueue(deps, std::move(process));
}

std::size_t enqueue_pending_applications(const ApplicationDeps& deps) {
	const std::vector<std::string> names = deps.database.with([](db::Database& db) { return list_pending(db, kMaxResumed); });
	for (const std::string& name : names) enqueue(deps, { .name = name, .recent_titles = {} });
	return names.size();
}

}
