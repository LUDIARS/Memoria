// Domain: web-frontend
#include "ui/tutorial/step_views.hpp"

#include <array>
#include <span>
#include <string_view>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/settings/auto_flags.hpp"
#include "ui/settings/maps_key_form.hpp"
#include "ui/settings/notice_screens.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui::tutorial_screen {

using portus::Json;

namespace {

constexpr std::array<std::string_view, kStepCount> kStepNames = { "許可", "AI の自動処理", "Chrome 拡張", "ノート", "位置と地図", "どこから始めるか" };

std::string step_address(std::size_t step) {
	return address(kPath, { { "step", std::to_string(step) } });
}

Html permissions(const Visit& visit) {
	return html(R"(<section class="panel"><h2>🔔 通知の許可</h2><p>要約・日記・調べものが終わったときに、ブラウザの通知で知らせます。ボタンを押すとブラウザが許可を聞くので、そのまま許可してください。</p>
<div class="actions">{}<span id="notice-permission" class="muted"></span></div>
<p class="muted">💡 iPhone と iPad では、Memoria を「ホーム画面に追加」して、アプリのように開いてから押してください (iOS 16.4 以降の決まりです)。</p></section>
<section class="panel"><h2>📍 位置について</h2><ul><li><b>作業場所・食事の登録・地図</b> は、使うときにブラウザが許可を聞きます。</li><li><b>1 日の軌跡</b> は、iPhone の OwnTracks から届きます (5 枚目)。</li>
<li><b>PC のまわりの WiFi</b> からおおよその位置を取ることもできます (環境変数 <code>MEMORIA_GOOGLE_GEOLOCATION_API_KEY</code> を入れたとき。Windows だけ・10 分おき)。</li></ul>
<p class="muted">使わなければ、位置は集めませんし、どこにも送りません。</p></section>)", subscribe_form(visit));
}

Html auto_flags(const Visit& visit) {
	return setting_form({ .id = "tutorial-auto", .title = "🚦 AI に自動でやらせる範囲", .action = std::string(kPath) + "/auto",
		.fields = html(R"(<p>はじめは、保存と同時に AI が要約や分類をします。AI をまだ用意していないときや、記録だけを溜めたいときは切ってください。</p>{}
<p class="muted">切っても、各画面の「再要約」「日記を生成」などのボタンは使えます。あとから <a href="/ui/settings/ai">設定 → AI / モデル</a> で変えられます。</p>)", auto_flag_fields(visit.get("/api/privacy/settings").at("settings"))) });
}

//拡張から届くまで、5 秒ごとに見直す
Html extension_state(const Visit& visit) {
	const Json status = visit.get("/api/extension/status");
	if (status.at("active").as_bool()) return html(R"(<p id="extension-state">{} 拡張とつながっています (5 分以内に届きました)</p>)", badge("✓", "good"));
	const std::string text = status.at("configured").as_bool() ? "最後に届いたのは " + date_time(status.at("last_seen")) + " です" : "拡張から届くのを待っています";
	return html(R"(<p id="extension-state" data-refresh="5" data-from="{}">{} {}</p>)", step_address(3), badge("⏳", "busy"), text);
}

Html extension(const Visit& visit) {
	return html(R"(<section class="panel"><h2>🧩 Chrome 拡張を入れる</h2><p>見ているページを Memoria に保存するための拡張です。はじめに 1 度だけ入れます。</p>
<ol class="guide-steps"><li>ブラウザの拡張機能のページを開く: <code id="extension-page">chrome://extensions</code> <button class="ghost small" type="button" id="copy-extension-page">番地を写す</button>
<div class="muted">決まりで、この画面からは開けません。写した番地を、新しいタブのアドレス欄に貼ってください。</div></li>
<li>右上の <b>デベロッパーモード</b> を入れる</li><li><b>「パッケージ化されていない拡張機能を読み込む」</b> を押し、このリポジトリの <code>extension</code> フォルダを選ぶ</li>
<li>拡張のオプションで、<b>サーバ URL</b> が <code>{}</code> になっているか確かめる<div class="muted">Tailscale などから開いているときも、拡張は同じ PC の Memoria に直接つなぐので、localhost のままで構いません。</div></li>
<li>どこかのページを開き、右上の Memoria のボタンを押す</li></ol>{}
<p id="extension-note" class="muted">💡 スマホには拡張がないので、Memoria を「ホーム画面に追加」して、共有のメニューから保存します。</p></section>)",
		visit.get("/api/server/info").at("extension_url").as_string(), extension_state(visit));
}

Html notes() {
	return html(R"(<section class="panel"><h2>📓 ノート</h2><p>この端末に溜めたノートを、見て、書き直せます。一覧を押すと読む画面が、「編集」を押すと書く画面が開きます。</p>
<p>AI 記事やブックマークは、「Tabula に登録」でノートに入れられます。</p><div class="actions"><a class="button ghost" href="/ui/notes">📓 ノートを開く</a></div></section>)");
}

Html location_keys(const Visit& visit, const std::string& new_key) {
	const bool has_key = visit.get("/api/locations/settings").at("has_key").as_bool();
	const Html key = new_key.empty() ? Html() : shown_once(new_key, "この合言葉が全部見えるのは、今だけです。OwnTracks の Password に入れてください。");
	Html out = html(R"(<section id="owntracks-key" class="panel"><h2>📍 OwnTracks (iPhone の位置。使うときだけ)</h2><p>iPhone のアプリ「OwnTracks」から、1 日の動きを受け取れます。つなぐための合言葉を作り、アプリの Password に入れます。</p>{}
<div class="actions">{}{}</div><p class="muted">アプリの設定のしかたは <a href="/ui/worklog/tracks/guide">軌跡の手引き</a> にあります。</p></section>)", key, has_key ? badge("合言葉あり", "good") : badge("合言葉なし"),
		action_button({ .action = std::string(kPath) + "/key", .label = has_key ? "合言葉を作り直す" : "合言葉を作る", .question = has_key ? "いまの合言葉は使えなくなり、つながっている端末から届かなくなります。作り直しますか？" : "", .part = "owntracks-key" }));
	out += maps_key_panel(visit);
	return out;
}

struct Feature {
	const char* path;
	const char* name;
	const char* note;
};
constexpr Feature kGathering[] = {
	{ "/ui/database/bookmarks", "📚 ブックマーク", "拡張で保存したページと、AI の要約" }, { "/ui/dig", "🔎 ディグる", "1 つのことを 3 段階で深く調べ、語の関係も図にする" },
	{ "/ui/database/dict", "📖 辞書", "調べものの中で出会った語を溜める" }, { "/ui/notes", "📓 ノート", "書き溜める場所" },
};
constexpr Feature kRecording[] = {
	{ "/ui/diary", "📅 日記と週報", "1 日と 1 週間を、AI が文章にまとめる" }, { "/ui/trends", "📊 傾向", "よく見る分野・サイト・言葉の移り変わり" }, { "/ui/tasks", "📝 タスク", "やること。Actio と同じものが見える" },
	{ "/ui/worklog", "🗒 ログ", "予定・コード・ブラウジングなどの 1 日の記録" },
};
constexpr Feature kBody[] = {
	{ "/ui/worklog/tracks", "🗺 軌跡", "1 日の動きを、地図 1 枚で" }, { "/ui/meals", "🍽 食事", "写真から、料理の名前・カロリー・栄養を推定する" }, { "/ui/database/workplace", "🏠 作業場所", "家・図書館・カフェにいた時間を記録する" },
};
constexpr Feature kAi[] = {
	{ "/ui/ai/recommend", "✨ おすすめ", "次に読むと面白そうなものを、AI が選ぶ" }, { "/ui/rss", "📰 ニュース", "気になるサイトの新しい記事" }, { "/ui/database/domain", "🏷 ドメイン", "サイトごとに、何の場所かを AI が分類する" },
};

Html feature_grid(std::string_view title, std::span<const Feature> features) {
	Html out;
	for (const Feature& feature : features) out += html(R"(<a class="feature" href="{}"><b>{}</b><small>{}</small></a>)", Link(feature.path), feature.name, feature.note);
	return html(R"(<h3>{}</h3><div class="feature-grid">{}</div>)", title, out);
}

Html starting_points() {
	Html grids = feature_grid("📚 知識を集める", kGathering);
	grids += feature_grid("📝 自分の動きを残す", kRecording);
	grids += feature_grid("📍 場所とからだ", kBody);
	grids += feature_grid("🤖 AI に聞く", kAi);
	return html(R"(<section class="panel"><h2>🚀 どこから始めますか？</h2><p>気になるものを押すと、その画面が開きます。右上の <b>💡 ヘルプ</b> で、使い方を見られます。</p>{}
<p class="muted">この案内は、<a href="/ui/settings/setup">設定 → セットアップ手順</a> からいつでも開けます。</p></section>)", grids);
}

}

Html step_body(const Visit& visit, std::size_t step, const std::string& new_key) {
	switch (step) {
		case 1: return permissions(visit);
		case 2: return auto_flags(visit);
		case 3: return extension(visit);
		case 4: return notes();
		case 5: return location_keys(visit, new_key);
		default: return starting_points();
	}
}

Html step_bar(std::size_t step) {
	Html items;
	std::size_t number = 1;
	for (const std::string_view name : kStepNames) {
		items += html(R"(<a class="{}" href="{}" data-part="screen">{}. {}</a>)", number == step ? "guide-step active" : "guide-step", Link(step_address(number)), number, name);
		++number;
	}
	return html(R"(<div class="guide-head"><h1>🎓 はじめての Memoria</h1><span class="muted">{} / {}</span></div><nav class="guide-bar" aria-label="案内の進み">{}</nav>)", step, kStepCount, items);
}

Html step_buttons(std::size_t step) {
	const auto finish = [](std::string_view label, std::string_view style) { return action_button({ .action = std::string(kPath) + "/finish", .label = label, .style = style }); };
	const Html before = step > 1 ? html(R"(<a class="button ghost" href="{}" data-part="screen">← 前へ</a>)", Link(step_address(step - 1))) : Html();
	const Html after = step < kStepCount ? html(R"(<a class="button" href="{}" data-part="screen">次へ →</a>)", Link(step_address(step + 1))) : finish("完了", "");
	return html(R"(<div class="toolbar guide-buttons">{}{}<span class="grow"></span>{}</div>)", before, step < kStepCount ? finish("ここで終わる", "ghost") : Html(), after);
}

}
