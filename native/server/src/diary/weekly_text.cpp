// Domain: memo-and-diary
#include "diary/weekly_text.hpp"

#include <cmath>
#include <cstddef>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kDayUnits = 1200;

std::string work_time(double minutes) {
	if (!std::isfinite(minutes) || minutes <= 0) return "0 分 (記録なし)";
	const double hours = std::floor(minutes / 60);
	const std::string rest = js::to_string(std::fmod(minutes, 60)) + " 分";
	if (hours <= 0) return rest;
	return js::to_string(hours) + " 時間" + (std::fmod(minutes, 60) > 0 ? " " + rest : "");
}

std::string totals_text(const WeekTotals& totals) {
	const auto count = [](double number) { return js::to_string(number) + " 件"; };
	return "- ⏱ 作業時間 (Sonnet 推定の週合計): " + work_time(totals.work_minutes)
		+ "\n- 🔖 ブックマーク新規追加: " + count(totals.bookmarks)
		+ "\n- 🌐 Web 訪問 (記録分): " + count(totals.visits)
		+ "\n- 🐙 GitHub commit: " + count(totals.github_commits) + " (API 取得)"
		+ "\n- 💻 ローカル commit (hook): " + count(totals.local_commits)
		+ "\n- 🤖 Claude Code 指示: " + count(totals.claude_prompts);
}

std::string days_text(const Json& days) {
	std::string out;
	for (const Json& day : days.items()) {
		std::string text = day.at("summary").as_string();
		if (text.empty()) text = day.at("work_content").as_string();
		if (text.empty()) text = "(日報なし)";
		const double minutes = day.at("work_minutes").as_number();
		out += (out.empty() ? "" : "\n\n") + std::string("### ") + day.at("date").as_string() + (minutes > 0 ? " [" + work_time(minutes) + "]" : "") + "\n" + js::slice_units(text, kDayUnits);
	}
	return out;
}

std::string repos_text(const Json& github) {
	std::string out;
	for (const Json& repo : github.at("repos").items()) {
		out += (out.empty() ? "" : "\n\n") + repo.at("repo").as_string() + ": " + js::to_string(repo.at("count")) + " commits\n";
		std::string samples;
		for (const Json& commit : repo.at("samples").items()) {
			samples += (samples.empty() ? "" : "\n") + std::string("  - ") + commit.at("sha").as_string() + " " + commit.at("message").as_string();
		}
		out += samples;
	}
	return out.empty() ? "(commit なし)" : out;
}

}

std::string weekly_prompt(const DateRange& week, const Json& days, const Json& github, const WeekTotals& totals) {
	return R"text(あなたは )text" + week.start + R"text( から )text" + week.end + R"text( までの「週報」を書きます。
7 日分の日報 + GitHub commit + 定量サマリ (= 週合計の作業時間 / ブックマーク数 / 訪問数 / commit 数 / Claude Code 指示数) から週全体を統合してください。

出力フォーマット (markdown のみ。 前置き不要):
## 今週やったこと
**2〜3 文以内**の超簡潔サマリ (詳細は書かない、 全体の流れを掴ませる程度)。
## 主な成果
- 箇条書き。 各行は「**(N commit)** プロジェクト名: やったこと」 のように **commit 数を必ず prefix** する。
- 進捗が大きかったプロジェクトを優先 (上位 5 件まで)。
## トピック別
- 学んだこと・調べたこと (作業内容ベース、 1-3 行)
## 来週への引き継ぎ
- 未完了 / フォローアップ (1-3 行)

出力ルール:
- 創作禁止。 日報と commit に基づくこと
- 数字 (commit 数 / 訪問数 / etc) は提示された定量サマリと一致させる
- リポジトリ名は短く (org/ は省いて末尾のみで OK)
- 全体で **300-500 字程度に収める**こと (短くまとめる)

## 入力 0: 定量サマリ (この数値は変えない)
)text" + totals_text(totals) + R"text(

## 入力 1: 日報サマリ (日付ごと)
)text" + days_text(days) + R"text(

## 入力 2: GitHub commit ヒストリ
)text" + repos_text(github);
}

std::string weekly_report(const DateRange& week, const WeekTotals& totals, const std::string& narrative) {
	return "# 週報 " + week.start + " 〜 " + week.end + "\n\n## 今週の定量サマリ\n" + totals_text(totals) + "\n\n" + std::string(portus::ecma_trim(narrative));
}

}
