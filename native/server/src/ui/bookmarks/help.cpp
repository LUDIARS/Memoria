// Domain: web-frontend
#include "ui/bookmarks/help.hpp"

namespace memoria::server::ui::bookmark_screen {

Html help() {
	return html(R"(<h3>🗄 ブックマーク</h3>
<h4>このタブで何ができるか</h4>
<p>Chrome 拡張で保存したページを一覧表示します。 各エントリに AI が「何の話か」 の要約を自動で付けてくれます。</p>
<h4>上のサブタブで切替</h4>
<ul><li>📖 辞書: 調べものの中で出会った用語の自分用辞書</li>
<li>🏷 ドメイン: サイトごとに「何屋か」 を覚えたデータ</li></ul>
<h4>使い方</h4>
<ul><li>Chrome 拡張のボタンで現在ページを保存 → AI が自動で要約 + カテゴリ分類 (設定 → 🚦 AI 自動処理 で OFF にできます)</li>
<li>左の「カテゴリ」 で AI 分類で絞り込み</li>
<li>札を押すと右に詳細が開き、「再要約」 ボタンで手動再生成</li></ul>
<h4>📌 スマホでブックマークしたい</h4>
<p>スマホは Chrome 拡張が使えないので、 Memoria を <b>PWA</b> としてインストールしてから OS の共有メニューで送ります。</p>
<ol><li>Memoria の URL を開いた状態でブラウザのメニュー → <b>「ホーム画面に追加」</b> または <b>「アプリをインストール」</b></li>
<li>シェアしたいページで <b>共有</b> ボタンを押す</li>
<li>共有先のリストから <b>Memoria</b> を選ぶと自動で保存キューに入ります</li></ol>
<p>iOS Safari は Web Share Target に対応しないので、 <a href="https://github.com/LUDIARS/Memoria/blob/main/docs/mobile-share.md" target="_blank" rel="noreferrer">iOS Shortcut テンプレート</a> を使ってください。</p>)");
}

}
