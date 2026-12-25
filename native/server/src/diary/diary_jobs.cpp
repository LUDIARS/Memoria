// Domain: memo-and-diary
#include "diary/diary_jobs.hpp"

#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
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

//1 日分の仕事が、順に書き込んで受け渡すもの
class DiaryRun {
public:
	DiaryRun(DiaryDeps deps, std::string date, std::string improve) : deps_(std::move(deps)), date_(std::move(date)), improve_(trimmed(improve)) {}

	void prepare() {
		metrics_ = deps_.database.with([&](db::Database& db) { return aggregate_day(db, date_, Lists::all); });
		deps_.database.with([&](db::Database& db) {
			notes_ = deps_.entries.find(db, date_).at("notes").as_string();
			standing_memo_ = trimmed(settings::load(db).text("diary.global_memo"));
			deps_.entries.save(db, pending());
		});
	}

	//集められなくても、理由を日記に残して先へ進む
	void collect_commits() {
		GithubAccess access = deps_.database.with([&](db::Database& db) { return github_access(db, deps_.env); });
		if (access.user.empty()) return;
		github_ = github::day_commits({
			.api_base = github::api_base(deps_.env), .token = std::move(access.token), .user = std::move(access.user), .repos = std::move(access.repos), .date = date_, .stop = deps_.stop,
		});
	}

	void write_work() {
		if (metrics_.is_null()) return;
		or_record_failure("work", [&] {
			const WorkMaterial material = deps_.database.with([&](db::Database& db) { return work_material(db, date_); });
			if (const std::optional<std::string> prompt = work_prompt(date_, metrics_, material)) work_ = read_work_content(ask(llm::Task::diary_work, *prompt));
			EntryPatch patch = pending();
			add_work(patch);
			save(patch);
		});
	}

	void write_highlights() {
		if (metrics_.is_null()) return;
		or_record_failure("highlights", [&] {
			const Json by_repo = github_by_repo(github_);
			const DayStory day{ .date = date_, .metrics = metrics_, .github = by_repo, .work_content = work_.content };
			const std::string highlights = ask(llm::Task::diary_highlights, highlights_prompt(day, notes_));
			EntryPatch patch = pending();
			add_work(patch);
			patch.summary = day_report(day, deps_.database.with([&](db::Database& db) { return weather_section(db, date_); }), highlights);
			patch.highlights = highlights;
			patch.status = "done";
			save(patch);
			deps_.notify(done_notice(date_, highlights));
		});
	}

private:
	[[nodiscard]] std::string ask(llm::Task task, const std::string& prompt) const {
		return deps_.llm.run({ .task = task, .prompt = with_requests(prompt, standing_memo_, improve_), .tools = std::nullopt, .timeout_ms = kReplyTimeoutMs });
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
		if (has_failed_) return;
		try {
			work();
		} catch (const std::exception& error) {
			has_failed_ = true;
			EntryPatch patch = pending();
			patch.status = "error";
			patch.large.github_commits = github_;
			patch.error = js::slice_units("[" + stage + "] " + error.what(), kErrorUnits);
			save(patch);
			throw;
		}
	}

	DiaryDeps deps_;
	std::string date_;
	std::string improve_;
	std::string standing_memo_;
	std::string notes_;
	Json metrics_;
	Json github_;
	WorkContent work_;
	bool has_failed_ = false;
};

}

void enqueue_diary(const DiaryDeps& deps, const std::string& date, const std::string& improve) {
	const auto run = std::make_shared<DiaryRun>(deps, date, improve);
	const auto add = [&](const char* kind, const std::string& title, void (DiaryRun::*stage)()) {
		deps.queue.enqueue(Json::object({ { "kind", kind }, { "date", date }, { "title", title } }), [run, stage] { ((*run).*stage)(); });
	};
	add("diary_prepare", "📅 " + date + " 集計", &DiaryRun::prepare);
	add("diary_github", "📥 " + date + " GitHub commits", &DiaryRun::collect_commits);
	add("diary_work", "📝 " + date + " 作業内容 (Sonnet)", &DiaryRun::write_work);
	add("diary_highlights", "✨ " + date + " ハイライト (Opus 1M)", &DiaryRun::write_highlights);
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
