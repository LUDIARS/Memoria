// Domain: daily-briefing
#include "recommendations/analysts.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "js/coerce.hpp"
#include "recommendations/materials.hpp"

namespace memoria::server::recommendations {

using portus::Json;

namespace {

constexpr AnalystKind kKinds[] = {
	{ "browser_history", "ブラウザ履歴", Axis::stagnation },
	{ "bookmarks", "ブクマ", Axis::stagnation },
	{ "git_commits", "git commit", Axis::stagnation },
	{ "claude_prompts", "Claude prompt", Axis::stagnation },
	{ "games_apps", "ゲーム / アプリ", Axis::stagnation },
	{ "notes_digs", "Dig", Axis::stagnation },
	{ "news", "ニュース", Axis::news_antenna },
	{ "ai_articles", "AI 記事", Axis::news_antenna },
};

constexpr std::size_t kMaxInterests = 20;
constexpr std::size_t kMaxRepos = 15;

//利用者自身の記録から、行き詰まっている所を探させる
std::string stagnation_prompt(const std::string& subject, const std::string& records) {
	return "あなたは「" + subject + "」 専門のアナリスト AI です (評価軸: 停滞分析→打開)。\n"
		"下記は直近 " + std::to_string(kMaterialDays) + " 日のユーザの " + subject + " です。\n"
		"\n"
		+ (records.empty() ? "(ログなし)" : records) + R"text(

このログから、 ユーザが **自分で停滞している** ポイントを抽出してください:
1. ユーザが「未解決のまま放置している」 と思われる調査トピック
2. 関心が高まっている領域 / 繰り返し触れているテーマ
3. 技術的・専門的に「もう一押し調べると突破できそう」 なポイント

出力フォーマット (JSON のみ、 5 件以内):
```json
[
  {
    "topic": "短いタイトル",
    "evidence": "ログから抽出した具体的根拠 (URL / commit / file 等)",
    "gap": "現状不足している情報",
    "suggestion": "次に調べる / 試すと良いこと"
  }
]
```
JSON 以外は出力しないでください。)text";
}

//外の記事から、利用者の関心に近いのに追えていないものを探させる
std::string antenna_prompt(const std::string& subject, const std::string& articles, const std::string& focus) {
	return "あなたは「" + subject + "」 を読み解くニュースアンテナ AI です (評価軸: ニュースアンテナ→不足補間)。\n"
		"\n"
		"## ユーザの関心・作業領域 (これと照らして「不足」 を判定する)\n"
		+ focus + "\n"
		"\n"
		"## 直近の " + subject + "\n"
		+ (articles.empty() ? "(記事なし)" : articles) + R"text(

上記の外界情報のうち、 **ユーザの関心・作業領域に関係するのに、 ユーザがまだ
追えていない / 取りこぼしていそうな** 重要・新出トピックを抽出してください。
既にユーザが追えていると思われる話題は除外し、 「不足の補間」 になるものだけ選ぶ。

出力フォーマット (JSON のみ、 5 件以内):
```json
[
  {
    "topic": "短いタイトル",
    "evidence": "根拠にした記事のタイトルと URL",
    "gap": "なぜこれがユーザの不足領域か (関心はあるが追えていない理由)",
    "suggestion": "これを補間するために読む / 試すと良いこと"
  }
]
```
JSON 以外は出力しないでください。)text";
}

//空でない値を、重なりを除いて " / " で繋ぐ
std::string distinct_values(const Json& rows, const char* column, std::size_t limit, bool is_unique) {
	std::vector<std::string> values;
	for (const Json& row : rows.items()) {
		const std::string& value = row.at(column).as_string();
		if (!value.empty() && values.size() < limit && !(is_unique && std::ranges::find(values, value) != values.end())) values.push_back(value);
	}
	std::string out;
	for (const std::string& value : values) out += (out.empty() ? "" : " / ") + value;
	return out;
}

//「足りていない」を決める手がかりになる、利用者の関心と作業中のもの
std::string focus_of(const Json& interests, const Json& commits) {
	const std::string themes = distinct_values(interests, "label", kMaxInterests, false);
	const std::string repos = distinct_values(commits, "source", kMaxRepos, true);
	std::string out;
	if (!themes.empty()) out = "関心テーマ: " + themes;
	if (!repos.empty()) out += (out.empty() ? "" : "\n") + ("作業中リポ/領域: " + repos);
	return out.empty() ? "(関心・作業領域の手がかりなし)" : out;
}

std::string amount(const Json& rows, const char* unit) {
	return std::to_string(rows.items().size()) + " " + unit;
}

}

std::string_view name_of(Axis axis) {
	return axis == Axis::stagnation ? "stagnation" : "news_antenna";
}

std::span<const AnalystKind> analyst_kinds() {
	return kKinds;
}

const AnalystKind* find_analyst_kind(std::string_view name) {
	const AnalystKind* kind = std::ranges::find(kKinds, name, &AnalystKind::name);
	return kind == std::end(kKinds) ? nullptr : kind;
}

std::vector<Assignment> assignments(db::Database& db) {
	const Json browser = visited_domains(db);
	const Json bookmarks = recent_bookmarks(db);
	const Json commits = recent_activity(db, "git_commit");
	const Json prompts = recent_activity(db, "claude_code_prompt");
	const Json games = played_games(db);
	const Json apps = used_apps(db);
	const Json digs = recent_digs(db);
	const Json news = top_news(db);
	const Json articles = ai_articles(db);
	const std::string focus = focus_of(enabled_interests(db), commits);
	return {
		{ find_analyst_kind("browser_history"), amount(browser, "domains"), stagnation_prompt("ブラウザ履歴", show_domains(browser)) },
		{ find_analyst_kind("bookmarks"), amount(bookmarks, "bookmarks"), stagnation_prompt("ブクマ", show_bookmarks(bookmarks)) },
		{ find_analyst_kind("git_commits"), amount(commits, "commits"), stagnation_prompt("git commit ログ", show_commits(commits)) },
		{ find_analyst_kind("claude_prompts"), amount(prompts, "prompts"), stagnation_prompt("Claude Code プロンプト履歴", show_prompts(prompts)) },
		{ find_analyst_kind("games_apps"), amount(games, "games") + " / " + amount(apps, "apps"), stagnation_prompt("ゲーム / アプリ利用ログ", show_games(games) + "\n\n" + show_apps(apps)) },
		{ find_analyst_kind("notes_digs"), amount(digs, "digs"), stagnation_prompt("Dig (深掘り検索) ログ", show_digs(digs)) },
		{ find_analyst_kind("news"), amount(news, "articles"), antenna_prompt("ニュース記事 (RSS / トレンド)", show_news(news), focus) },
		{ find_analyst_kind("ai_articles"), amount(articles, "ai-articles"), antenna_prompt("AI 記事 (自動生成のナレッジ記事)", show_ai_articles(articles), focus) },
	};
}

}
