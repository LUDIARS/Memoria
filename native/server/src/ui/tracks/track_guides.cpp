// Domain: web-frontend
#include "ui/tracks/track_guides.hpp"

namespace memoria::server::ui::track_screen {

Html help() {
	return html(R"(<h3>🗺 軌跡</h3><h4>この画面で何ができるか</h4>
<p>1 日の動きを、地図 1 枚で見られます。点の色で、歩き・乗り物・止まっている、を分けています。</p>
<p>歩いた距離と時間は、時速 1〜5 km の区間だけを数えます (1 日 20 km まで)。今日の画面を開いている間は、届いた点をすぐ描きます。</p>
<h4>位置はどこから入るか</h4><ul><li>iPhone の OwnTracks (続けて送ります。合言葉は「🔑 受け口の鍵」で作ります)</li>
<li>PC のまわりの WiFi (環境変数 <code>MEMORIA_GOOGLE_GEOLOCATION_API_KEY</code> を入れたとき。10 分おき・Windows だけ)</li>
<li>作業場所のチェックインや食事の登録で押す「現在地」(押したときに、ブラウザが許可を聞きます)</li></ul>
<h4>描き方を変える</h4><p>点を線でつなぐか、近すぎる点を間引くかは、<a href="/ui/settings/api">設定 → 連携 / API key</a> で変えられます。</p>)");
}

Html owntracks_guide() {
	const Html before = html(R"(<p>Memoria は MQTT の受け口 (1883 番) を中に持っているので、ほかのソフトを入れずに、iPhone の OwnTracks から直に受け取れます。</p>
<h3>1. 受け口の鍵を作る</h3><p>軌跡の画面の「🔑 受け口の鍵」で「🎲 新しい鍵を作る」を押し、出てきた 32 桁を控えます (全部見えるのは 1 度だけです)。</p>
<h3>2. 通り道を VPN の中に閉じる (おすすめ)</h3><p>受け口をインターネットにそのまま出すと、位置がいつも外から見えかねません。Tailscale などで、自分の端末どうしだけにします。</p>
<ul><li>PC と iPhone を、同じ Tailscale に入れる</li><li>受ける相手を絞るなら、環境変数 <code>MEMORIA_MQTT_BROKER_HOST</code> に PC の Tailscale の番地を入れる</li></ul>)");
	const Html phone = html(R"(<h3>3. iPhone の OwnTracks</h3><dl class="facts"><dt>Mode</dt><dd>MQTT</dd><dt>Host</dt><dd>PC の Tailscale の番地</dd><dt>Port</dt><dd>1883</dd><dt>WebSocket</dt><dd>OFF</dd>
<dt>User</dt><dd>好きな名前 (<code>MEMORIA_MQTT_USERNAME</code> を決めたときは、それ)</dd><dt>Password</dt><dd>1 で作った鍵</dd><dt>TopicID / Device</dt><dd>何でもよい (<code>owntracks/+/+</code> を受け取ります)</dd><dt>Reporting</dt><dd>Move (電池を長持ちさせるなら Significant)</dd></dl>
<h3>4. MQTT が使えないとき (HTTP)</h3><dl class="facts"><dt>Mode</dt><dd>HTTP</dd><dt>URL</dt><dd>https://(公開している名前)/api/locations/ingest</dd><dt>Password</dt><dd>1 で作った鍵</dd></dl>)");
	const Html after = html(R"(<h3>5. WiFi で作業場所を決める</h3><p>Memoria の動く PC がつないでいる WiFi の名前でも、作業場所を決められます。<a href="/ui/database/workplace">データベース → 作業場所</a> で、その場所の「WiFi SSID」に名前を入れてください。</p>
<h3>6. やめるとき</h3><ul><li>iPhone の OwnTracks の送信を切る</li><li>「🔑 受け口の鍵」の「鍵をなくす」を押す</li><li>MQTT の受け口ごと止めるなら、環境変数 <code>MEMORIA_MQTT_BROKER=off</code></li></ul>
<p class="muted">くわしくは <a href="https://github.com/LUDIARS/Memoria/blob/main/docs/mqtt-vpn-setup.md" target="_blank" rel="noopener noreferrer">docs/mqtt-vpn-setup.md</a></p>)");
	return html(R"({}{}{})", before, phone, after);
}

}
