// Domain: memo-and-diary
#include "diary/diary_jobs.hpp"

#include <cmath>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include <lapilli/url.hpp>
#include <portus/text.hpp>

#include "diary/day_metrics.hpp"
#include "diary/github_access.hpp"
#include "diary/github_by_repo.hpp"
#include "diary/highlights.hpp"
#include "diary/weather_section.hpp"
#include "diary/work_content.hpp"
#include "github/api_client.hpp"
#include "github/day_commits.hpp"
#include "js/text.hpp"
#include "settings/store.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr int kReplyTimeoutMs = 600'000;
constexpr std::size_t kErrorUnits = 500;
constexpr std::size_t kNoticeUnits = 140;

std::string trimmed(const std::string& text) {
	return std::string(portus::ecma_trim(text));
}

//2 行目までを 1 行にして見せる
push::Notice done_notice(const std::string& date, const std::string& highlights) {
	const std::size_t first_end = highlights.find('\n');
	std::string head = highlights.substr(0, first_end == std::string::npos ? first_end : highlights.find('\n', first_end + 1));
	if (first_end != std::string::npos) head[first_end] = ' ';
	return {
		.title = "📝 " + date + " の日記が完成しました",
		.body = highlights.empty() ? "作業内容とハイライトが揃いました" : js::slice_units(head, kNoticeUnits),
		.tag = "memoria-diary-" + date,
		.url = "/?tab=diary&date=" + lapilli::url::encode_uri_component(date),
	};
}

const chains::Part kMaterials{ .name = "materials" };
const chains::Part kDayMetrics{ .name = "day-metrics", .failure = "storage-failed" };
const chains::Part kGithubCommits{ .name = "github-commits", .failure = "github-unavailable" };
const chains::Part kWork{ .name = "work", .failure = "llm-failed", .after = "materials", .effect = portus::UnitEffect::committed };
const chains::Part kHighlights{ .name = "highlights", .failure = "llm-failed", .after = "work", .effect = portus::UnitEffect::committed };

std::size_t count_of(const Json& list) {
	return list.items().size();
}

//1 日分の仕事が、順に書き込んで受け渡すもの
class DiaryRun {
public:
	DiaryRun(DiaryDeps deps, std::string date, std::string improve) : deps_(std::move(deps)), date_(std::move(date)), improve_(trimmed(improve)) {}

	//戻り値は、書き終えた日記
	Json make(chains::Step& step) {
		stop_ = step.stop();
		step.plan(kWork);
		step.plan(kHighlights);
		try {
			step.run(kMaterials, [this](chains::Step& materials) { collect(materials); });
			or_record_failure("work", [&] { step.run(kWork, [this](chains::Step& unit) { write_work(unit); }); });
			or_record_failure("highlights", [&] { step.run(kHighlights, [this](chains::Step& unit) { write_highlights(unit); }); });
		} catch (const runtime::Stopped&) {
			if (step.is_cancelled()) record_cancel();
			throw;
		}
		return Json::object({
			{ "date", date_ }, { "summary", summary_ }, { "highlights", highlights_ }, { "workContent", work_.content }, { "workMinutes", whole_minutes() },
		});
	}

private:
	void collect(chains::Step& materials) {
		std::future<void> commits = std::async(std::launch::async, [&] {
			(void)materials.attempt(kGithubCommits, [this](chains::Step& unit) { collect_commits(unit); });
		});
		materials.run(kDayMetrics, [this](chains::Step& unit) { prepare(unit); });
		commits.get();
	}

	void prepare(chains::Step& unit) {
		metrics_ = deps_.database.with([&](db::Database& db) { return aggregate_day(db, date_, Lists::all); });
		deps_.database.with([&](db::Database& db) {
			const Json before = deps_.entries.find(db, date_);
			notes_ = before.at("notes").as_string();
			status_before_ = before.at("status").as_string();
			error_before_ = before.at("error").as_string();
			standing_memo_ = trimmed(settings::load(db).text("diary.global_memo"));
			deps_.entries.save(db, pending());
		});
		unit.result(Json::object({
			{ "events", metrics_.at("sources").at("activity_events") }, { "bookmarks", metrics_.at("bookmarks").at("created_total") }, { "digs", metrics_.at("digs_total") },
		}));
	}

	//集められなくても、理由を日記に残して先へ進む
	void collect_commits(chains::Step& unit) {
		GithubAccess access = deps_.database.with([&](db::Database& db) { return github_access(db, deps_.env); });
		Json failed = Json::array();
		if (!access.user.empty()) {
			github_ = github::day_commits({
				.api_base = github::api_base(deps_.env), .token = std::move(access.token), .user = std::move(access.user), .repos = std::move(access.repos), .date = date_, .stop = stop_,
			});
			if (const Json* error = github_.find("error")) throw std::runtime_error(error->as_string());
			for (const Json& error : github_.at("errors").items()) failed.push_back(error.as_string().substr(0, error.as_string().find(':')));
		}
		unit.result(Json::object({ { "commits", count_of(github_.at("commits")) }, { "failedRepos", std::move(failed) } }));
	}

	void write_work(chains::Step& unit) {
		const WorkMaterial material = deps_.database.with([&](db::Database& db) { return work_material(db, date_); });
		if (const std::optional<std::string> prompt = work_prompt(date_, metrics_, material)) work_ = read_work_content(ask(llm::Task::diary_work, *prompt));
		EntryPatch patch = pending();
		add_work(patch);
		save(patch);
		unit.result(Json::object({ { "workContent", work_.content }, { "workMinutes", whole_minutes() } }));
	}

	void write_highlights(chains::Step& unit) {
		const Json by_repo = github_by_repo(github_);
		const DayStory day{ .date = date_, .metrics = metrics_, .github = by_repo, .work_content = work_.content };
		highlights_ = ask(llm::Task::diary_highlights, highlights_prompt(day, notes_));
		summary_ = day_report(day, deps_.database.with([&](db::Database& db) { return weather_section(db, date_); }), highlights_);
		EntryPatch patch = pending();
		add_work(patch);
		patch.summary = summary_;
		patch.highlights = highlights_;
		patch.status = "done";
		save(patch);
		unit.result(Json::object({ { "summary", summary_ }, { "highlights", highlights_ } }));
		deps_.notify(done_notice(date_, highlights_));
	}

	[[nodiscard]] std::string ask(llm::Task task, const std::string& prompt) const {
		return deps_.llm.run({ .task = task, .prompt = with_requests(prompt, standing_memo_, improve_), .tools = {}, .timeout_ms = kReplyTimeoutMs, .stop = stop_ });
	}

	//封筒には整数だけを入れる
	[[nodiscard]] Json whole_minutes() const {
		return work_.minutes ? Json(std::llround(*work_.minutes)) : Json();
	}

	[[nodiscard]] EntryPatch pending() const {
		EntryPatch patch;
		patch.date = date_;
		patch.status = "pending";
		patch.large.metrics = metrics_;
		return patch;
	}

	void add_work(EntryPatch& patch) const {
		patch.work_content = work_.content;
		patch.work_minutes = work_.minutes;
		patch.large.github_commits = github_;
	}

	void save(const EntryPatch& patch) const {
		deps_.database.with([&](db::Database& db) { deps_.entries.save(db, patch); });
	}

	void or_record_failure(const std::string& stage, const std::function<void()>& work) {
		try {
			work();
		} catch (const std::exception& error) {
			EntryPatch patch = pending();
			patch.status = "error";
			patch.large.github_commits = github_;
			patch.error = js::slice_units("[" + stage + "] " + error.what(), kErrorUnits);
			save(patch);
			throw;
		}
	}

	//次の起動で積み直さないように、「作成中」のままにしない。前に書き上がっていた日記は、そのまま読めるように戻す
	void record_cancel() const {
		if (metrics_.is_null()) return;		//まだ何も書いていない
		EntryPatch patch;
		patch.date = date_;
		const bool was_settled = status_before_ == "done" || status_before_ == "error";
		patch.status = was_settled ? status_before_ : "error";
		if (!was_settled) patch.error = "作成を取り消しました";
		else if (!error_before_.empty()) patch.error = error_before_;
		save(patch);
	}

	DiaryDeps deps_;
	std::string date_;
	std::string improve_;
	std::string standing_memo_;
	std::string notes_;
	std::string status_before_;
	std::string error_before_;
	runtime::StopFlag stop_;
	Json metrics_;
	Json github_;
	WorkContent work_;
	std::string summary_;
	std::string highlights_;
};

}

void enqueue_diary(const DiaryDeps& deps, const std::string& date, const std::string& improve) {
	enqueue_diary(deps, date, improve, deps.chains.open(kDiaryLane, date));
}

void enqueue_diary(const DiaryDeps& deps, const std::string& date, const std::string& improve, const chains::WorkPtr& work) {
	Json meta = Json::object({ { "kind", "diary" }, { "date", date }, { "title", "📝 " + date + " の日記" } });
	deps.queue.enqueue(std::move(meta), [run = std::make_shared<DiaryRun>(deps, date, improve), work] {
		work->run([&](chains::Step& step) { return run->make(step); });
	});
}

std::vector<std::string> enqueue_pending_diaries(const DiaryDeps& deps) {
	std::vector<std::string> dates;
	deps.database.with([&](db::Database& db) {
		db.prepare(R"sql(
			SELECT date FROM diary_entries
			WHERE status = 'pending'
			  AND date >= date('now', '-14 days', 'localtime')
			ORDER BY date DESC)sql")
			.for_each([&](const auto& row) { dates.push_back(row.column_text(0)); });
		//メモを書いただけの日も pending になる。集計がまだ無く、メモだけがある日は、生成を始めていない
		std::erase_if(dates, [&](const std::string& date) {
			const Json entry = deps.entries.find(db, date);
			return entry.at("metrics").is_null() && !entry.at("notes").as_string().empty();
		});
	});
	for (const std::string& date : dates) enqueue_diary(deps, date, "");
	return dates;
}

}
