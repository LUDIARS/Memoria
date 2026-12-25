// Domain: ai-hub
#include "ai_hub/advice.hpp"

#include <algorithm>
#include <cstddef>
#include <future>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "js/text.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr int kWindowDays = 7;
constexpr int kMaxTasksPerStatus = 30;
//LLM に見せる数と長さ (UTF-16 の単位)
constexpr std::size_t kShownCommits = 50;
constexpr std::size_t kShownTasks = 30;
constexpr std::size_t kDiaryUnits = 600;
constexpr std::size_t kCommitUnits = 120;
constexpr std::size_t kTitleUnits = 100;
constexpr std::size_t kLongTextUnits = 2000;

const chains::Part kMaterials{ .name = "materials" };
const chains::Part kRecords{ .name = "records", .failure = "storage-failed" };
const chains::Part kTasks{ .name = "tasks", .is_required = false, .failure = "actio-unavailable" };
const chains::Part kWrite{ .name = "write", .failure = "llm-failed", .after = "materials" };
const chains::Part kSave{ .name = "save", .failure = "storage-failed", .after = "write", .effect = portus::UnitEffect::committed };

struct Material {
	std::string start;
	Json diaries;
	Json commits;
	Json recommendation;
	Json news;
	Json tasks = Json::array();
	bool has_tasks = true;		//タスクの置き場から読めた
};

std::string first_day(const std::string& date) {
	const std::optional<std::int64_t> midnight = js::parse_date(date + "T00:00:00");
	return midnight ? js::local_date_shifted(*midnight, 1 - kWindowDays) : "NaN-NaN-NaN";		//日付でない文字は、どの日記にも当たらない
}

Material collect(const AdviceDeps& deps, const std::string& date, chains::Step& step) {
	Material material;
	material.start = first_day(date);
	std::future<void> tasks = std::async(std::launch::async, [&] {
		const std::optional<std::string> problem = step.attempt(kTasks, [&](chains::Step& unit) {
			for (Json& task : deps.sources.unfinished_tasks(kMaxTasksPerStatus)) material.tasks.push_back(std::move(task));
			unit.result(Json::object({ { "count", material.tasks.items().size() } }));
		});
		if (!problem) return;
		material.has_tasks = false;
		deps.log.warn("[ai-hub] writing an advice without the tasks: " + *problem);
	});
	step.run(kRecords, [&](chains::Step& unit) {
		deps.database.with([&](db::Database& db) {
			material.diaries = deps.sources.diaries(db, material.start, date);
			material.commits = deps.sources.commits(db);
			material.recommendation = deps.sources.latest_recommendation(db);
			material.news = deps.sources.latest_news_digest(db);
		});
		unit.result(Json::object({ { "diaries", material.diaries.items().size() }, { "commits", material.commits.items().size() } }));
	});
	tasks.get();
	return material;
}

//頭から most 件を line で文にし、separator で繋ぐ。1 つも無ければ empty
template <class Line>
std::string lines(const Json& rows, std::size_t most, const char* separator, const char* empty, Line line) {
	std::string out;
	for (std::size_t i = 0; i < std::min(most, rows.items().size()); ++i) out += (i == 0 ? "" : separator) + line(rows.items()[i]);
	return rows.items().empty() ? empty : out;
}

std::string diary_text(const Json& diary) {
	const std::string& summary = diary.at("summary").as_string();
	return "### " + diary.at("date").as_string() + " (" + js::to_string(diary.at("status")) + ")\n" + js::slice_units(summary.empty() ? diary.at("work_content").as_string() : summary, kDiaryUnits);
}

std::string commit_line(const Json& commit) {
	constexpr std::size_t kDateLength = 10;
	return "- " + js::slice_units(commit.at("occurred_at").as_string(), kDateLength) + " " + commit.at("source").as_string() + ": " + js::slice_units(commit.at("content").as_string(), kCommitUnits);
}

std::string task_line(const Json& task) {
	return "- [" + js::to_string(task.at("status")) + "] " + js::slice_units(task.at("title").as_string(), kTitleUnits);
}

std::string long_text(const Json& text, const char* empty) {
	return text.as_string().empty() ? empty : js::slice_units(text.as_string(), kLongTextUnits);
}

std::string advice_prompt(const Material& material, const std::string& date) {
	return "あなたはユーザの 1 週間の生活・作業データを俯瞰して、 次の一手を助言するコーチだ。\n"
		"以下のデータをもとに、 実行可能で具体的な助言を Markdown で書け。 過度な精神論は避け、\n"
		"データに根拠を置く。 良かった点 / 詰まっている点 / 次にやるべきこと を中心に。\n"
		"\n"
		"## 期間: " + material.start + " 〜 " + date + "\n"
		"\n"
		"## 日記\n" + lines(material.diaries, material.diaries.items().size(), "\n\n", "(日記なし)", diary_text) + "\n"
		"\n"
		"## git commit (傾向)\n" + lines(material.commits, kShownCommits, "\n", "(commit なし)", commit_line) + "\n"
		"\n"
		"## 最新のおすすめ (recommendation)\n" + long_text(material.recommendation.at("results_json"), "(おすすめ実行なし)") + "\n"
		"\n"
		"## ニュースダイジェスト\n" + long_text(material.news.at("content"), "(ニュースダイジェストなし)") + "\n"
		"\n"
		"## 未完了タスク\n" + lines(material.tasks, kShownTasks, "\n", material.has_tasks ? "(タスクなし)" : "(タスクは読めなかった)", task_line) + "\n"
		"\n"
		"## 出力\n"
		"Markdown の助言本文だけを返せ (前後の説明・コードフェンス不要)。";
}

//使った材料の数
Json summary_of(const Material& material) {
	return Json::object({
		{ "diaries", material.diaries.items().size() }, { "commits", material.commits.items().size() }, { "tasks", material.tasks.items().size() },
		{ "has_recommendation", material.recommendation.is_null() ? 0 : 1 }, { "has_rss_digest", material.news.is_null() ? 0 : 1 },
	});
}

Json advise(const AdviceDeps& deps, const std::string& date, chains::Step& step) {
	for (const chains::Part* const part : { &kMaterials, &kWrite, &kSave }) step.plan(*part);
	Material material;
	step.run(kMaterials, [&](chains::Step& unit) { material = collect(deps, date, unit); });
	const std::string body = step.run(kWrite, [&](chains::Step& unit) {
		std::string out(portus::ecma_trim(deps.llm.run({ .task = llm::Task::ai_advice, .prompt = advice_prompt(material, date), .tools = {}, .stop = unit.stop() })));
		if (out.empty()) throw std::runtime_error("LLM が助言を返しませんでした");		//失敗の文を、最新の助言として残さない
		unit.result(Json::object({ { "chars", portus::utf16_length(out) } }));
		return out;
	});
	return step.run(kSave, [&](chains::Step& unit) {
		const std::string summary = summary_of(material).dump();
		deps.log.info("[ai-hub] advice of " + date + ": " + summary);
		Json advice = deps.database.with([&](db::Database& db) {
			db::execute(db, "INSERT INTO ai_advice (for_date, body_md, data_summary) VALUES (?, ?, ?)", { date, body, summary });
			return latest_advice(db);
		});
		unit.result(Json::object({ { "adviceId", advice.at("id") } }));
		return advice;
	});
}

}

Json latest_advice(db::Database& db) {
	Json row = db::select_one(db, "SELECT id, for_date, body_md, data_summary, created_at FROM ai_advice ORDER BY created_at DESC LIMIT 1");
	if (row.is_null()) return row;
	Json summary = db::parsed_or_null(row.at("data_summary"));
	row.set("data_summary", summary.is_object() ? std::move(summary) : Json());
	return row;
}

Json make_advice(const AdviceDeps& deps, const std::string& date) {
	return deps.chains.run_here(kAdviceLane, kAdviceTarget, [&](chains::Step& step) { return advise(deps, date, step); });
}

void start_advice(const AdviceDeps& deps, const std::string& date, const chains::WorkPtr& work) {
	deps.chains.run_in_background(work, [deps, date](chains::Step& step) { return Json::object({ { "advice", advise(deps, date, step) } }); });
}

}
