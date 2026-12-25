// Domain: llm-observatory
#include "llm_usage/sync.hpp"

#include <algorithm>
#include <chrono>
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

constexpr std::size_t kMaxBatches = 64;
constexpr std::chrono::milliseconds kStopCheck{ 200 };

const chains::Part kFind{ .name = "find-logs", .failure = "logs-unreadable" };
const chains::Part kLogs{ .name = "logs", .failure = "storage-failed", .after = "find-logs", .effect = portus::UnitEffect::committed };
const chains::Part kReprice{ .name = "reprice", .failure = "storage-failed", .after = "logs", .effect = portus::UnitEffect::committed };

struct Counts {
	std::size_t imported = 0;
	std::size_t unchanged = 0;
	std::size_t failed = 0;
	std::size_t responses = 0;
};

//最近の記録と、前の読み方で読んだ古い記録 (読み直すと、プロジェクトなどが分かることがある)
std::vector<LogFile> logs_to_read(const SyncDeps& deps, double cutoff_ms, const runtime::StopFlag& stop) {
	std::vector<LogFile> files = recent_logs(log_roots(deps.env), cutoff_ms, stop);
	std::set<std::string> paths;
	for (const LogFile& file : files) paths.insert(file.path);
	const std::vector<LogFile> older = deps.database.with(logs_read_by_older_parser);
	for (const LogFile& known : older) {
		if (paths.contains(known.path)) continue;
		if (std::optional<LogFile> file = look_at(known.path, known.provider)) files.push_back(std::move(*file));		//もう無い記録の使用量は、そのまま残す
	}
	return files;
}

void read_one(const SyncDeps& deps, const LogFile& file, double cutoff_ms, const runtime::StopFlag& stop, Counts& counts) {
	if (deps.database.with([&](db::Database& db) { return is_current(db, file); })) {
		++counts.unchanged;
		return;
	}
	const std::optional<double> earliest = deps.database.with([&](db::Database& db) { return earliest_response(db, file.path); });
	const ParsedLog parsed = read_log(file, std::min(cutoff_ms, earliest.value_or(cutoff_ms)), stop);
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

bool UsageSync::begin() {
	if (status_.at("state").as_string() == "running") return false;
	status_ = status_view("running", now_text());
	return true;
}

Json UsageSync::start() {
	const std::lock_guard lock(mutex_);
	if (runtime::is_stopped(deps_.stop) || !begin()) return status_;
	if (worker_.joinable()) worker_.join();		//前の回は、様子を「済み」にしたところで終わっている
	worker_ = std::thread([this] {
		try {
			(void)deps_.chains.run_here(kSyncLane, kOnlyTarget, [this](chains::Step& step) { return run(step); });
		} catch (const runtime::Stopped&) {
			//途中まで読んだ分は残っている。続きは次に頼まれたときに読む
		} catch (const std::exception&) {
			//理由は様子にある
		}
	});
	return status_;
}

void UsageSync::start(const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this](chains::Step& step) {
		const bool is_mine = [this] {
			const std::lock_guard lock(mutex_);
			return begin();
		}();
		return is_mine ? run(step) : wait_for_other(step);
	});
}

Json UsageSync::wait_for_other(const chains::Step& step) {
	std::unique_lock lock(mutex_);
	while (status_.at("state").as_string() == "running") {
		if (runtime::is_stopped(step.stop())) throw runtime::Stopped{};
		is_finished_.wait_for(lock, kStopCheck);
	}
	if (status_.at("result").is_null()) throw chains::Failure("sync-failed", true, "使用量を読めませんでした", portus::UnitEffect::partial);
	return status_.at("result");
}

void UsageSync::set_progress(std::size_t current, std::size_t total) {
	const std::lock_guard lock(mutex_);
	status_.set("progress", progress_view(current, total));
}

void UsageSync::finish(const char* state, const char* outcome_name, Json outcome) {
	const std::lock_guard lock(mutex_);
	status_.set("completedAt", now_text());
	status_.set(outcome_name, std::move(outcome));
	status_.set("state", state);
	is_finished_.notify_all();
}

Json UsageSync::run(chains::Step& step) {
	try {
		Json result = read_logs(step);
		const std::optional<std::string> problem = step.attempt({ .name = "inventory", .failure = "storage-failed", .effect = portus::UnitEffect::committed }, [this](chains::Step& unit) { take_inventory(unit); });
		if (problem) deps_.log.error("[llm-usage] inventory failed: " + *problem);
		result.set("inventoryCaptured", !problem);
		finish("complete", "result", result);
		return result;
	} catch (const runtime::Stopped&) {
		//本体が終わるときの様子は、もう誰も読まない
		if (step.is_cancelled()) finish("failed", "error", "取り消しました");
		throw;
	} catch (const std::exception& error) {
		deps_.log.error("[llm-usage] sync failed: " + std::string(error.what()));
		finish("failed", "error", error.what());
		throw;
	}
}

void UsageSync::take_inventory(chains::Step& step) {
	const InventorySnapshot inventory = capture_inventory({ deps_.database, deps_.env, deps_.llm_config() }, step);
	deps_.database.with([&](db::Database& db) { save_inventory(db, inventory); });
}

Json UsageSync::read_logs(chains::Step& step) {
	step.plan(kFind);
	step.plan(kLogs);
	step.plan(kReprice);
	const auto cutoff_ms = static_cast<double>(import_window_start(import_days(deps_.env), portus::now_ms()));
	const std::vector<LogFile> files = step.run(kFind, [&](chains::Step& unit) {
		std::vector<LogFile> found = logs_to_read(deps_, cutoff_ms, unit.stop());
		unit.result(Json::object({ { "sources", found.size() } }));
		return found;
	});
	set_progress(0, files.size());
	Counts total;
	std::size_t done = 0;
	const auto read = [&](const LogFile& file, Counts& counts) {
		try {
			read_one(deps_, file, cutoff_ms, step.stop(), counts);
		} catch (const std::exception& error) {
			++counts.failed;
			const std::string message = error.what();
			deps_.database.with([&](db::Database& db) { record_failure(db, file, message, now_text()); });
		}
		set_progress(++done, files.size());
	};
	step.run(kLogs, [&](chains::Step& logs) {
		const std::size_t batch_size = std::max<std::size_t>((files.size() + kMaxBatches - 1) / kMaxBatches, 1);
		for (std::size_t first = 0; first < files.size(); first += batch_size) {
			logs.run({ .name = "log-batch", .key = "b" + std::to_string(first / batch_size + 1), .failure = "storage-failed", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) {
				Counts counts;
				for (std::size_t i = first; i < std::min(first + batch_size, files.size()); ++i) read(files[i], counts);
				unit.result(Json::object({ { "imported", counts.imported }, { "unchanged", counts.unchanged }, { "failed", counts.failed }, { "responses", counts.responses } }));
				total.imported += counts.imported;
				total.unchanged += counts.unchanged;
				total.failed += counts.failed;
				total.responses += counts.responses;
			});
		}
	});
	const std::size_t repriced = step.run(kReprice, [&](chains::Step& unit) {
		const std::size_t count = deps_.database.with(reprice);
		unit.result(Json::object({ { "responses", count } }));
		return count;
	});
	return Json::object({
		{ "scannedSources", files.size() }, { "importedSources", total.imported }, { "unchangedSources", total.unchanged }, { "failedSources", total.failed },
		{ "importedResponses", total.responses }, { "repricedResponses", repriced }, { "inventoryCaptured", false },
	});
}

}
