// Domain: activity-tracking
#include "applications/application_jobs.hpp"

#include <exception>
#include <utility>

#include <portus/text.hpp>

#include "js/text.hpp"

namespace memoria::server::applications {

using portus::Json;

namespace {

constexpr std::size_t kMaxError = 500;

}

std::optional<std::string> classify_and_save(const ApplicationDeps& deps, const Process& process) {
	try {
		const Classification found = classify(process, deps.llm);
		deps.database.with([&](db::Database& db) { save(db, process.name, found); });
		return std::nullopt;
	} catch (const std::exception& error) {
		deps.database.with([&](db::Database& db) { save_failure(db, process.name, js::slice_units(error.what(), kMaxError)); });
		return error.what();
	}
}

void enqueue_new_application(const ApplicationDeps& deps, Process process) {
	process.name = std::string(portus::ecma_trim(process.name));
	if (process.name.empty()) return;
	const bool is_new = deps.database.with([&](db::Database& db) { return insert_pending(db, process.name); });
	if (!is_new) return;
	Json meta = Json::object({ { "kind", "application" }, { "processName", process.name }, { "title", process.name } });
	deps.queue.enqueue(std::move(meta), [deps, process = std::move(process)] { (void)classify_and_save(deps, process); });
}

}
