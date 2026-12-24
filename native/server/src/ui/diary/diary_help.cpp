// Domain: web-frontend
#include "ui/diary/diary_help.hpp"

namespace memoria::server::ui::diary_screen {

Html help() {
	return html(R"(<h3>📅 日記 / 週報</h3>
<h4>このタブで何ができるか</h4>
<p>1 日の終わりに、 AI がその日の作業を文章にまとめてくれます。</p>
<h4>3 段階で生成</h4>
<ol><li>AI が時間ごとに「何時に何していたか」 を文章化</li>
<li>プログラムで commit / 訪問 / GPS を集計</li>
<li>もう 1 つの AI が「今日のハイライト」 にまとめる</li></ol>
<p>毎日 0:05 に前日分を自動生成。 週報は日曜 23:00。 (両方とも 設定 → 🚦 AI 自動処理 で OFF にできます)</p>
<h4>常設メモ</h4>
<p>設定 → 📝 日記の常設メモ に「自分はこういう人」 を書いておくと、 日記に毎回反映されます。</p>)");
}

}
