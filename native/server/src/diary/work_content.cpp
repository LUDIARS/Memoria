// Domain: memo-and-diary
#include "diary/work_content.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "diary/activity_text.hpp"
#include "diary/material_text.hpp"
#include "diary/stored_time.hpp"
#include "js/coerce.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kMaxPageLines = 800;			//多い日は新しいほうだけを渡す
constexpr std::int64_t kSamePageMs = 120'000;		//続けて開いた同じページは、この間なら 1 行にまとめる
constexpr double kMinutesPerDay = 24 * 60;

std::string page_line(const std::string& time, const std::string& url) {
	return local_clock(time).value_or("??:??") + " " + url;
}

std::string last_lines(const std::vector<std::string>& lines, std::size_t limit) {
	std::string out;
	for (std::size_t at = lines.size() - std::min(lines.size(), limit); at < lines.size(); ++at) out += (out.empty() ? "" : "\n") + lines[at];
	return out;
}

//開くたびの記録が無い日は、URL ごとの記録で代える
std::string pages_touched_on(db::Database& db, const std::string& date) {
	std::vector<std::string> lines;
	db.prepare(R"sql(
		SELECT v.url, v.last_seen_at FROM page_visits v
		WHERE date(v.last_seen_at, 'localtime') = ?
		ORDER BY v.last_seen_at ASC)sql")
		.bind_all(date).for_each([&](const auto& row) { lines.push_back(page_line(row.column_text(1), row.column_text(0))); });
	return last_lines(lines, lines.size());
}

std::string pages_on(db::Database& db, const std::string& date) {
	std::vector<std::string> lines;
	std::string last_url;
	std::int64_t last_time = 0;
	db.prepare(R"sql(
		SELECT url, visited_at
		FROM visit_events
		WHERE date(visited_at, 'localtime') = ?
		ORDER BY visited_at ASC)sql")
		.bind_all(date).for_each([&](const auto& row) {
			const std::string url = row.column_text(0);
			const std::string visited_at = row.column_text(1);
			const std::int64_t time = parse_stored_time(visited_at).value_or(0);
			if (url == last_url && std::abs(time - last_time) < kSamePageMs) return;
			lines.push_back(page_line(visited_at, url));
			last_url = url;
			last_time = time;
		});
	return lines.empty() ? pages_touched_on(db, date) : last_lines(lines, kMaxPageLines);
}

//利用者のアプリ (プラグイン) が、その日の出来事として書いた文
std::string plugin_notes_on(db::Database& db, const std::string& date) {
	const Json entries = db::select_all(db, "SELECT plugin_id, summary, data_json FROM plugin_diary_entries WHERE date = ? ORDER BY created_at ASC", { date });
	std::string out;
	for (const Json& entry : entries.items()) {
		const std::string& data = entry.at("data_json").as_string();
		out += (out.empty() ? "" : "\n") + std::string("・[") + entry.at("plugin_id").as_string() + "] " + entry.at("summary").as_string() + (data.empty() ? "" : " " + data);
	}
	return out.empty() ? "(なし)" : out;
}

bool is_blank(char c) {
	return c == ' ' || c == '\t';
}

void skip_blanks(std::string_view& text) {
	while (!text.empty() && is_blank(text.front())) text.remove_prefix(1);
}

//"WORK_MINUTES: 360" だけの行。大文字と小文字は問わない
std::optional<double> read_minutes_line(std::string_view line) {
	constexpr std::string_view kWork = "WORK";
	constexpr std::string_view kMinutes = "MINUTES";
	constexpr std::string_view kWideColon = "：";
	constexpr std::size_t kMaxDigits = 5;
	const auto take = [&](std::string_view word) {
		if (portus::to_lower(line.substr(0, word.size())) != portus::to_lower(word)) return false;
		line.remove_prefix(word.size());
		return true;
	};
	skip_blanks(line);
	if (!take(kWork) || !(take("_") || take(" ")) || !take(kMinutes)) return std::nullopt;
	skip_blanks(line);
	if (!take(":") && !take(kWideColon)) return std::nullopt;
	skip_blanks(line);
	const std::size_t digits = std::min(line.find_first_not_of("0123456789"), line.size());
	if (digits == 0 || digits > kMaxDigits || line.find_first_not_of(" \t", digits) != std::string_view::npos) return std::nullopt;
	return portus::js_number(line.substr(0, digits));
}

//at から始まる行の終わり (正規表現の $ と同じく、U+2028 と U+2029 も行の切れ目)
std::size_t line_end(std::string_view text, std::size_t at) {
	for (; at < text.size(); ++at) {
		if (text[at] == '\n' || text[at] == '\r' || text.substr(at).starts_with("\u2028") || text.substr(at).starts_with("\u2029")) return at;
	}
	return text.size();
}

}

WorkMaterial work_material(db::Database& db, const std::string& date) {
	return { .pages = pages_on(db, date), .plugin_notes = plugin_notes_on(db, date) };
}

std::optional<std::string> work_prompt(const std::string& date, const Json& metrics, const WorkMaterial& material) {
	const std::string events = activity_timeline(metrics.at("activity"));
	if (portus::ecma_trim(material.pages).empty() && portus::ecma_trim(events).empty()) return std::nullopt;
	return R"text(あなたは )text" + date + R"text( の「作業内容」セクションを書きます。
ブラウザ閲覧履歴 (URL + 時刻) と開発活動 (git commit / Claude Code への指示) を両方読み、
**大まかな時間帯**で何をしていたかを 1 文でまとめ、
その下に主な作業を箇条書きで添えてください。細かい行動を全部書く必要はありません。

出力フォーマット (markdown のみ。前置き・コードフェンス禁止):

```
HH:MM～HH:MM： <その時間帯に何をしていたかを 1 文>
主な作業
・<具体的な内容> (HH:MM頃)
・<具体的な内容> (HH:MM頃)
・<具体的な内容>

HH:MM～HH:MM： 記録なし

HH:MM～HH:MM： <次の時間帯>
主な作業
・<具体的な内容> (HH:MM頃)

WORK_MINUTES: <整数>
```

時間帯のルール:
- 1 ブロック = 2〜4 時間が目安。細かく刻みすぎない。
- 活動が連続する時間帯はまとめる。間が 30 分以上空いたら別ブロック。
- ログのない時間帯 (寝てる / PC 離れてた等と推察できる範囲) は「記録なし」と書く
- 開始は最初のアクセス時刻、終了は次の活動開始 or 最終アクセス

内容のルール:
- 1 文目はその時間帯のテーマ (例: 「Memoria の UI 改修をしていた」)
- 「主な作業」は 2〜5 個、重要度の高い順
- 推測でも断定口調 (◯◯を確認)。「〜していたと推測」「〜と思われる」は不要
- ドメイン名や URL を直接出さず、内容で書く
- 同じ時間帯で複数テーマがあれば 1 ブロックにまとめて 1 文で言及してから箇条書き

## 作業時間の見積もり (最終行に必ず WORK_MINUTES を出す)
本文の最後に空行 1 つを挟んで `WORK_MINUTES: <整数>` を必ず付けてください。
- 単位は「分」。整数 (例: 360)。
- 各時間帯の本文を見て「実際に集中して作業していた時間」を合計してください。
  単純な開始〜終了の wall clock ではなく、移動・休憩・離席・SNS 流し見等は除く。
- ブラウザのタブが開きっぱなしでもアクセス記録に動きがない時間は作業していないとみなす。
- 「記録なし」のブロックは 0 分。
- **重要**: 開発活動 (git commit / Claude Code への指示) は強い作業シグナル。
  ブラウザ履歴が空でも、 commit / 指示が連続している時間帯は作業していたとみなす。
  特にスマホ開発・ターミナル中心の作業日はブラウザ履歴がほぼ無いので、
  開発活動を主たる根拠にして時間帯を組み立てる。
- 24 時間 (1440 分) を超えてはいけない。実態として 12 時間を超えるのは長時間集中日のみ。
- 推定材料が足りない (例: 1 件しかアクセスがない、 開発活動も 0) 場合は WORK_MINUTES: 0 と書く。

日付: )text" + date + R"text(
総アクセス: )text" + js::to_string(metrics.at("total_events")) + R"text(
ユニークドメイン: )text" + js::to_string(metrics.at("unique_domains")) + R"text(
開発活動: )text" + activity_counts(metrics.at("activity")).value_or("(なし)") + R"text(

URL 履歴 (時刻 + URL):
)text" + (material.pages.empty() ? "(ブラウザ閲覧記録なし)" : material.pages) + R"text(

開発活動 (時刻 + イベント):
)text" + (events.empty() ? "(なし)" : events) + R"text(

アプリ使用 (フォアグラウンド時間、 入力アクティブ秒):
)text" + apps_text(metrics.at("apps")) + R"text(

ゲームプレイ (Steam playtime delta):
)text" + games_text(metrics.at("games")) + R"text(

※ アプリ / ゲーム情報は時間帯まとめの根拠として使う。 例:
  - 🎮 ゲーム合計が長い時間帯 → 「ゲームをしていた」 として 1 ブロック
  - 💼 仕事 / 🎨 クリエイティブ系アプリの時間 → 作業として扱う (URL の薄い日でも作業時間として認める)
  - 「主な作業」 に具体アプリ名 (VSCode / Photoshop / 特定ゲーム名) を入れて良い
  - WORK_MINUTES の見積もりにアプリ入力アクティブ秒も考慮する (= 仕事系アプリの active_min は作業時間)。 ゲームは作業に含めない。

プラグインからの寄稿 (ユーザーアプリが記録した出来事。 内容に応じて時間帯まとめへ織り込む):
)text" + material.plugin_notes;
}

WorkContent read_work_content(const std::string& reply) {
	std::optional<double> minutes;
	std::size_t content_end = reply.size();
	for (std::size_t start = 0; start <= reply.size();) {
		const std::size_t end = line_end(reply, start);
		if (const std::optional<double> found = read_minutes_line(std::string_view(reply).substr(start, end - start))) {
			minutes = found;
			content_end = start;
		}
		const std::size_t separator = end < reply.size() && static_cast<unsigned char>(reply[end]) == 0xE2 ? 3 : 1;
		start = end + separator;
	}
	if (minutes && *minutes > kMinutesPerDay) minutes.reset();
	return { .content = std::string(portus::ecma_trim(std::string_view(reply).substr(0, content_end))), .minutes = minutes };
}

}
