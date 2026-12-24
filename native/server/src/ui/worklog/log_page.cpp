// Domain: web-frontend
#include "ui/worklog/log_page.hpp"

#include <utility>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::worklog_screen {

namespace {

Html help() {
	return html(R"(<h3>📝 ログ</h3>
<p>自分の 1 日の動きを、いろいろな視点で見るためのタブです。上で日付を選ぶと、中のタブを移っても同じ日を見られます。</p>
<ul><li>⚠ エラー: 失敗した要求と、画面で起きた失敗</li>
<li>📋 予定: サーバが起動した・止まった時刻</li>
<li>🐙 GitHub / 🤖 Claude Code / 💎 Gemini / 📜 Codex: その日のコミットと、AI への指示</li>
<li>🌐 ブラウジング / 🔎 ディグ: 見たページと、調べもの</li>
<li>🗺 軌跡: 1 日の動きを地図 1 枚で</li>
<li>💻 アプリ / 🎮 ゲーム: パソコンを使っていた時間</li>
<li>🧾 レシート / 💳 クレカ / 💰 消費傾向: 支出の記録</li>
<li>📊 開発量: 日ごとのマージとコミットの数</li></ul>)");
}

}

std::string path_of(std::string_view sub) {
	return "/ui/worklog/" + std::string(sub);
}

std::string asked_date(const Visit& visit) {
	const std::string date = visit.query("date");
	return !date.empty() && shifted_day(date, 0) == date ? date : today();
}

std::string day_address(std::string_view sub, const std::string& date) {
	return address(path_of(sub), { { "date", date } });
}

Page plain_page(std::string_view sub, Html body) {
	return { .tab = "worklog", .sub = sub, .body = std::move(body), .styles = { "worklog.css" }, .help = help() };
}

portus::Reply show_day(const Visit& visit, const DayLog& log) {
	return visit.show(plain_page(log.sub, html(R"(<div class="log-head">{}<a class="button ghost" href="{}" data-part="screen">更新</a><span class="muted">{}{}</span></div>{})",
		day_bar(path_of(log.sub), log.date), Link(day_address(log.sub, log.date)), calendar_day(log.date), log.summary.empty() ? std::string() : " · " + log.summary, log.body)));
}

}
