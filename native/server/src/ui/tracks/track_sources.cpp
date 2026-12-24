// Domain: web-frontend
#include "ui/tracks/track_sources.hpp"

#include <portus/json.hpp>

#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::track_screen {

using portus::Json;

namespace {

constexpr std::string_view kKeyParts = "track-key track-gps";

std::string text_or(const Json& value, std::string_view fallback) {
	const std::string& text = value.as_string();
	return text.empty() ? std::string(fallback) : text;
}

Html key_state(const Json& key) {
	if (!key.at("has_key").as_bool()) return html(R"(<b>未設定</b> <span class="muted">(鍵が無くても受け取ります)</span>)");
	return html(R"(<code>{}</code> <span class="muted">{}</span>)", key.at("key_preview").as_string(), key.at("source") == Json("env") ? "(環境変数で決めています)" : "(設定済み)");
}

Html made_key(const std::string& made) {
	if (made.empty()) return {};
	return html(R"(<div class="made-key"><p>⚠ この鍵が全部見えるのは、<b>今だけ</b>です。OwnTracks の Password に貼ってください。</p>
<code>{}</code> <button class="ghost small" type="button" data-copy="{}">📋 コピー</button></div>)", made, made);
}

}

Html gps_source(const Visit& visit) {
	const Json source = visit.get("/api/external/stats").at("location");
	const bool is_active = source.at("active").as_bool();
	const bool has_key = source.at("configured").as_bool();
	const Html state = is_active ? badge("届いています", "good") : has_key ? badge("待っています", "busy") : badge("届いていません", "plain");
	const std::string_view hint = is_active ? "この 24 時間に、端末から点が届いています。"
		: has_key ? "受け口の鍵はあります。端末の OwnTracks が送っているか確かめてください。"
		: "受け口の鍵がまだありません。下の「🔑 受け口の鍵」で作ってください。手順は「📖 設定のしかた」にあります。";
	return html(R"(<section id="track-gps" class="panel"><h3>📍 端末からの位置 (OwnTracks) {}</h3>
<dl class="facts"><dt>この 24 時間</dt><dd>{} 点</dd><dt>この 7 日</dt><dd>{} 点</dd><dt>端末</dt><dd>{} 台</dd><dt>最後</dt><dd>{}</dd></dl><p class="muted">{}</p>
<a class="button ghost small" href="/ui/worklog/tracks/guide" data-part="popup">📖 設定のしかた</a></section>)",
		state, grouped(source.at("count_24h").as_number()), grouped(source.at("count_7d").as_number()), grouped(source.at("device_count").as_number()), date_time(source.at("latest")), hint);
}

Html connection_to_load() {
	return html(R"(<section id="track-connection" class="panel" data-load="/ui/worklog/tracks/connection"><h3>📡 Memoria の動く PC の接続</h3><p class="muted">調べています…</p></section>)");
}

Html connection(const Visit& visit) {
	const Json network = visit.get("/api/wifi/current");
	if (network.find("supported") && !network.at("supported").as_bool()) return html(R"(<section id="track-connection" hidden></section>)");
	const std::string& place = network.at("workplace").at("name").as_string();
	const bool is_wired = network.at("wired").as_bool();
	const bool is_online = is_wired || !network.at("ssid").as_string().empty();
	const std::string& source = network.at("source").as_string();
	return html(R"(<section id="track-connection" class="panel"><h3>📡 Memoria の動く PC の接続 {}</h3>
<dl class="facts"><dt>WiFi (SSID)</dt><dd>{}</dd><dt>BSSID</dt><dd>{}</dd><dt>有線</dt><dd>{}</dd><dt>作業場所</dt><dd>{}</dd><dt>何で決めたか</dt><dd>{}</dd></dl>
<p class="muted">端末の GPS、WiFi、有線 (自宅とみなす) の順に見て、先に分かったもので場所を決めます。</p>
<button class="ghost small" type="button" data-again>もう一度調べる</button></section>)",
		!place.empty() ? badge("場所が分かりました", "good") : is_online ? badge("登録の無い場所", "busy") : badge("つながっていません", "plain"),
		text_or(network.at("ssid"), "(つながっていません)"), text_or(network.at("bssid"), kNothing), is_wired ? "つながっています" : "つながっていません",
		place.empty() ? "(当てはまる登録がありません)" : place, source == "wifi" ? "📶 WiFi の名前" : source == "wired" ? "🔌 有線 (自宅)" : std::string(kNothing));
}

Html ingest_key(const Visit& visit, const std::string& made) {
	const Json key = visit.get("/api/locations/settings");
	const bool has_key = key.at("has_key").as_bool();
	const Html clear = !has_key ? Html() : action_button({
		.action = "/ui/worklog/tracks/key/clear", .label = "鍵をなくす", .style = "danger",
		.question = "受け口の鍵をなくしますか？\n公開用の名前で外から届くようにしている場合、鍵を知らない人も位置を送れるようになります。", .part = kKeyParts,
	});
	return html(R"(<details id="track-key" class="panel" {}><summary>🔑 受け口の鍵 (ingest key)</summary><p>{}</p>{}
<div class="actions">{}{}</div>
<p class="muted">端末から HTTP (<code>POST /api/locations/ingest</code>) で送るときの合言葉です。MQTT で送るときも、OwnTracks の Password に同じものを入れます。</p></details>)",
		portus::markup::open(!made.empty()), key_state(key), made_key(made),
		action_button({
			.action = "/ui/worklog/tracks/key/make", .label = "🎲 新しい鍵を作る", .style = "",
			.question = has_key ? "新しい鍵を作りますか？\n今の鍵は使えなくなり、OwnTracks の Password を入れ替える必要があります。" : "", .part = kKeyParts,
		}), clear);
}

}
