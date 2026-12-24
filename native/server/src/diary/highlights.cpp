// Domain: memo-and-diary
#include "diary/highlights.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#include <portus/text.hpp>

#include "browsing/page_address.hpp"
#include "diary/activity_text.hpp"
#include "diary/material_text.hpp"
#include "diary/stored_time.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kMaxDomains = 8;
constexpr std::size_t kPromptDigUnits = 300;
constexpr std::size_t kReportDigUnits = 250;
constexpr std::size_t kReportKinds = 6;
constexpr std::size_t kReportApps = 8;

std::string shown(const Json& value) {
	return js::to_string(value);
}

std::string or_none(std::string text) {
	return text.empty() ? "(なし)" : std::move(text);
}

//保存した・開いたしおりのドメイン。出てきた順に 8 つまで
std::string bookmark_domains(const Json& bookmarks) {
	std::vector<std::string> domains;
	for (const char* list : { "created", "accessed" }) {
		for (const Json& bookmark : bookmarks.at(list).items()) {
			if (domains.size() == kMaxDomains) break;
			const std::optional<std::string> host = browsing::host_of(bookmark.at("url").as_string());
			if (host && std::ranges::find(domains, *host) == domains.end()) domains.push_back(*host);
		}
	}
	std::string out;
	for (std::size_t at = 0; at < domains.size(); ++at) out += (at == 0 ? "" : ", ") + domains[at];
	return out;
}

std::string commit_lines(const Json& github) {
	std::string out;
	for (const Json& repo : github.at("repos").items()) out += (out.empty() ? "- " : "\n- ") + repo.at("repo").as_string() + ": " + shown(repo.at("count")) + " commits";
	return out;
}

std::string dig_lines(const Json& digs, bool with_status, std::size_t summary_units) {
	std::string out;
	for (const Json& dig : digs.items()) {
		const std::string& summary = dig.at("summary").as_string();
		out += (out.empty() ? "- 「" : "\n- 「") + dig.at("query").as_string() + "」 (" + shown(dig.at("source_count")) + " 件のソース" + (with_status ? ", " + dig.at("status").as_string() : "") + ")"
			+ (summary.empty() ? "" : "\n  " + js::slice_units(summary, summary_units));
	}
	return out;
}

std::string hours_text(const Json& hours) {
	std::string out;
	for (const Json& hour : hours.items()) out += (out.empty() ? "" : ",") + shown(hour);
	return out;
}

std::string apps_section(const Json& apps) {
	const Json::Array& top = apps.at("top").items();
	if (top.empty()) return "";
	std::string out = "## アプリ使用 (" + duration_text(apps.at("total_minutes").as_number()) + ")";
	const Json::Array& kinds = apps.at("by_kind").items();
	for (std::size_t at = 0; at < std::min(kinds.size(), kReportKinds); ++at) {
		out += (at == 0 ? "\n" : " / ") + kinds[at].at("kind").as_string() + " " + duration_text(kinds[at].at("minutes").as_number());
	}
	for (std::size_t at = 0; at < std::min(top.size(), kReportApps); ++at) {
		const std::string& kind = top[at].at("kind").as_string();
		out += "\n- " + top[at].at("display_name").as_string() + " (" + (kind.empty() ? "?" : kind) + "): " + duration_text(top[at].at("minutes").as_number());
	}
	return out;
}

std::string games_section(const Json& games) {
	const Json::Array& items = games.at("items").items();
	if (items.empty()) return "";
	std::string out = "## ゲームプレイ (" + duration_text(games.at("total_minutes").as_number()) + ")";
	for (const Json& game : items) out += "\n- 🎮 " + game.at("name").as_string() + ": " + duration_text(game.at("minutes").as_number()) + played_span(game);
	return out;
}

}

std::string highlights_prompt(const DayStory& day, const std::string& notes) {
	const Json& metrics = day.metrics;
	const Json& bookmarks = metrics.at("bookmarks");
	return "あなたは " + day.date + R"text( の「ハイライト」セクションを書きます。
以下の情報を統合し、その日の重要なポイントを箇条書きで 3〜6 個。
事実ベース。憶測や創作はしない。重要度の高い順。

## 入力 1: 作業内容 (時系列)
)text" + or_none(day.work_content) + R"text(

## 入力 2: 新規ブックマーク件数
)text" + std::to_string(bookmarks.at("created").items().size()) + " 件 (再訪 " + std::to_string(bookmarks.at("accessed").items().size()) + R"text( 件)
主なドメイン: )text" + bookmark_domains(bookmarks) + R"text(

## 入力 3: GitHub commits (リポジトリごとの件数)
)text" + or_none(commit_lines(day.github)) + R"text(

## 入力 3b: ローカル開発活動 (git commit + Claude Code 指示)
)text" + activity_text(metrics.at("activity")) + R"text(

## 入力 3c: アプリ使用 (フォアグラウンド時間)
)text" + apps_text(metrics.at("apps")) + R"text(

## 入力 3d: ゲームプレイ (Steam playtime delta)
)text" + games_text(metrics.at("games")) + R"text(

## 入力 4: 当日のディグ調査 (検索 + 取得した情報源)
)text" + or_none(dig_lines(metrics.at("digs"), true, kPromptDigUnits)) + R"text(

## メタ情報
総アクセス: )text" + shown(metrics.at("total_events")) + " / アクティブ時間帯: " + hours_text(metrics.at("active_hours")) + R"text(

## 移動 (GPS 軌跡 — OwnTracks 由来、参考情報)
)text" + gps_text(metrics.at("gps")) + R"text(
※ GPS は jitter があるため数値は概算。場所推定は座標から自然に解釈できる範囲のみ書くこと (推測しすぎない)。

## サーバ停止 (5 分超のダウンタイム)
)text" + downtimes_text(metrics.at("downtimes")) + R"text(
上記時間帯はアクセスログが欠落しているので、その時間帯の活動についてはデータがない旨を簡潔に注記してください。

## 食事 (写真投稿 + AI 推定 / 手動補正、 参考情報)
)text" + meals_text(metrics) + R"text(
※ カロリーは推定値で誤差を含む。 ハイライトに含める時は「総カロリー約 X kcal」 のような概数表記で。

## カロリーバランス (適正 vs 摂取 vs 消費)
)text" + calories_text(metrics.at("caloric_balance")) + "\n\n" + (notes.empty() ? "" : "## ユーザのメモ・補足 (反映してください)\n" + notes + "\n") + R"text(

出力フォーマット (markdown のみ。前置き不要):
- ハイライト1
- ハイライト2)text";
}

std::string day_report(const DayStory& day, const std::string& weather, const std::string& highlights) {
	const auto titled = [](const std::string& title, const std::string& text) { return text.empty() ? "" : "## " + title + "\n" + text; };
	const auto trimmed_body = [&](const std::string& title, const std::string& text) { return text.empty() ? "" : "## " + title + "\n" + std::string(portus::ecma_trim(text)); };
	std::string out;
	for (const std::string& section : {
		weather, trimmed_body("作業内容", day.work_content), titled("ディグ調査", dig_lines(day.metrics.at("digs"), false, kReportDigUnits)),
		titled("GitHub commits (" + shown(day.github.at("total")) + " 件)", commit_lines(day.github)), activity_section(day.metrics.at("activity")),
		apps_section(day.metrics.at("apps")), games_section(day.metrics.at("games")), trimmed_body("ハイライト", highlights),
	}) {
		if (!section.empty()) out += (out.empty() ? "" : "\n\n") + section;
	}
	return out;
}

std::string with_requests(std::string prompt, const std::string& standing_memo, const std::string& this_time) {
	if (!standing_memo.empty()) prompt += "\n\n## ユーザの常設メモ (毎回参照)\n" + standing_memo;
	if (!this_time.empty()) prompt += "\n\n## このターンだけの改善指示 (最優先)\n" + this_time;
	return prompt;
}

}
