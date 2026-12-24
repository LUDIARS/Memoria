// Domain: llm-observatory
#include "llm_usage/sync.hpp"

#include <algorithm>
#include <exception>
#include <set>
#include <utility>

#include <portus/util.hpp>

#include "js/date_parse.hpp"
#include "llm_usage/inventory.hpp"
#include "llm_usage/jst_calendar.hpp"
#include "llm_usage/log_files.hpp"
#include "llm_usage/logs.hpp"
#include "llm_usage/store.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

std::string now_text() {
	return js::iso_string(static_cast<double>(portus::now_ms()));
}

Json progress_view(std::size_t current, std::size_t total) {
	return Json::object({ { "current", current }, { "total", total } });
}

Json status_view(const char* state, Json started_at) {
	return Json::object({ { "state", state }, { "startedAt", std::move(started_at) }, { "completedAt", nullptr }, { "progress", progress_view(0, 0) }, { "result", nullptr }, { "error", nullptr } });
}

struct Counts {
	std::size_t imported = 0;
	std::size_t unchanged = 0;
	std::size_t failed = 0;
	std::size_t responses = 0;
};

//最近の記録と、前の読み方で読んだ古い記録 (読み直すと、プロジェクトなどが分かることがある)
std::vector<LogFile> logs_to_read(const SyncDeps& deps, double cutoff_ms) {
	std::vector<LogFile> files = recent_logs(log_roots(deps.env), cutoff_ms, deps.stop);
	std::set<std::string> paths;
	for (const LogFile& file : files) paths.insert(file.path);
	const std::vector<LogFile> older = deps.database.with(logs_read_by_older_parser);
	for (const LogFile& known : older) {
		if (paths.contains(known.path)) continue;
		if (std::optional<LogFile> file = look_at(known.path, known.provider)) files.push_back(std::move(*file));		//もう無い記録の使用量は、そのまま残す
	}
	return files;
}

void read_one(const SyncDeps& deps, const LogFile& file, double cutoff_ms, Counts& counts) {
	if (deps.database.with([&](db::Database& db) { return is_current(db, file); })) {
		++counts.unchanged;
		return;
	}
	const std::optional<double> earliest = deps.database.with([&](db::Database& db) { return earliest_response(db, file.path); });
	const ParsedLog parsed = read_log(file, std::min(cutoff_ms, earliest.value_or(cutoff_ms)), deps.stop);
	counts.responses += deps.database.with([&](db::Database& db) { return import_log(db, file, parsed, now_text()); });
	++counts.imported;
}

}

UsageSync::UsageSync(SyncDeps deps) : deps_(std::move(deps)), status_(status_view("idle", nullptr)) {}

UsageSync::~UsageSync() {
	stop();
}

void UsageSync::stop() {
	std::thread worker;
	{
		const std::lock_guard lock(mutex_);
		worker = std::move(worker_);
	}
	if (worker.joinable()) worker.join();
}

Json UsageSync::status() {
	const std::lock_guard lock(mutex_);
	return status_;
}

Json UsageSync::start() {
	const std::lock_guard lock(mutex_);
	if (runtime::is_stopped(deps_.stop) || status_.at("state").as_string() == "running") return status_;
	if (worker_.joinable()) worker_.join();		//前の回は、様子を「済み」にしたところで終わっている
	worker_ = std::thread([this] { run(); });
	status_ = status_view("running", now_text());
	return status_;
}

void UsageSync::set_progress(std::size_t current, std::size_t total) {
	const std::lock_guard lock(mutex_);
	status_.set("progress", progress_view(current, total));
}

void UsageSync::finish(const char* state, const char* outcome_name, Json outcome) {
	const std::lock_guard lock(mutex_);
	status_.set("state", state);
	status_.set("completedAt", now_text());
	status_.set(outcome_name, std::move(outcome));
}

void UsageSync::run() {
	{
		const std::lock_guard lock(mutex_);		//start() が様子を書き終えるのを待つ
	}
	try {
		Json result = read_logs();
		const InventorySnapshot inventory = capture_inventory({ deps_.database, deps_.env, deps_.llm_config(), deps_.stop });
		deps_.database.with([&](db::Database& db) { save_inventory(db, inventory); });
		result.set("inventoryCaptured", true);
		finish("complete", "result", std::move(result));
	} catch (const runtime::Stopped&) {
		//途中まで読んだ分は残っている。続きは次に頼まれたときに読む
	} catch (const std::exception& error) {
		deps_.log.error("[llm-usage] sync failed: " + std::string(error.what()));
		finish("failed", "error", error.what());
	}
}

Json UsageSync::read_logs() {
	const auto cutoff_ms = static_cast<double>(import_window_start(import_days(deps_.env), portus::now_ms()));
	const std::vector<LogFile> files = logs_to_read(deps_, cutoff_ms);
	set_progress(0, files.size());
	Counts counts;
	std::size_t done = 0;
	for (const LogFile& file : files) {
		try {
			read_one(deps_, file, cutoff_ms, counts);
		} catch (const std::exception& error) {
			++counts.failed;
			const std::string message = error.what();
			deps_.database.with([&](db::Database& db) { record_failure(db, file, message, now_text()); });
		}
		set_progress(++done, files.size());
	}
	const std::size_t repriced = deps_.database.with(reprice);
	return Json::object({
		{ "scannedSources", files.size() }, { "importedSources", counts.imported }, { "unchangedSources", counts.unchanged }, { "failedSources", counts.failed },
		{ "importedResponses", counts.responses }, { "repricedResponses", repriced }, { "inventoryCaptured", false },
	});
}

}
