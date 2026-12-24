// Domain: web-frontend
#include "ui/settings/notice_screens.hpp"

#include <cstddef>
#include <string>

#include <portus/json.hpp>

#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/settings/notices";

Html device(const Json& item) {
	constexpr std::size_t kMaxAgentUnits = 80;
	const std::string id = plain(item.at("id"));
	const std::string& agent = item.at("user_agent").as_string();
	return html(R"(<li><div class="toolbar">{}<span>#{} <small class="muted">{}</small></span><span class="grow"></span>{}</div></li>)",
		item.at("revoked_at").is_null() ? badge("有効", "good") : badge("失効", "bad"), id, agent.empty() ? "(不明な端末)" : js::slice_units(agent, kMaxAgentUnits),
		action_button({ .action = std::string(kPath) + "/" + id + "/remove", .label = "解除", .question = "この端末の通知を解除しますか？", .part = "devices" }));
}

Html devices(const Visit& visit) {
	Html items;
	const Json subscriptions = visit.get("/api/push/subscriptions");
	for (const Json& item : subscriptions.at("items").items()) items += device(item);
	return html(R"(<section id="devices" class="panel"><h3>登録した端末</h3>{}<ul class="rows">{}</ul></section>)", items.empty() ? empty_note("登録された端末はまだありません") : Html(), items);
}

Reply show(Visit& visit) {
	const Html body = html(R"(<section class="panel"><h2>📱 通知 (WebPush)</h2>
<p>日記生成完了などをこの端末に通知します。iOS は<strong>「ホーム画面に追加」して PWA として開いた状態</strong>でないと、通知許可ダイアログが出ません (16.4 以降の仕様)。</p>
<div class="actions">{}{}</div></section>{})",
		subscribe_form(visit), action_button({ .action = std::string(kPath) + "/test", .label = "テスト送信", .part = "devices" }), devices(visit));
	return visit.show({ .tab = "settings", .sub = "notices", .body = body, .scripts = { "notices.js" } });
}

Reply add(Visit& visit) {
	const Form& form = visit.form();
	visit.send("POST", "/api/push/subscribe", Json::object({
		{ "endpoint", form.text_or_null("endpoint") }, { "keys", Json::object({ { "p256dh", form.text_or_null("p256dh") }, { "auth", form.text_or_null("auth") } }) },
	}));
	return visit.back(kPath, "✅ この端末の通知を有効にしました");
}

Reply test(Visit& visit) {
	const Json sent = visit.send("POST", "/api/push/test", Json::object());
	return visit.go(kPath, "送信: " + plain(sent.at("sent")) + " / 失効: " + plain(sent.at("revoked")) + " / エラー: " + std::to_string(sent.at("errors").items().size()));
}

Reply remove(Visit& visit) {
	visit.send("DELETE", "/api/push/subscriptions/" + path_part(visit.variable("id")));
	return visit.go(kPath, "解除しました");
}

}

//欄は notices.js が、ブラウザから受け取った登録で埋める
Html subscribe_form(const Visit& visit) {
	return html(R"(<form class="inline" id="subscribe" method="post" action="/ui/settings/notices/add" data-key="{}" data-part="devices?">
<input type="hidden" name="endpoint"><input type="hidden" name="p256dh"><input type="hidden" name="auth"><button data-while="登録中…">この端末で通知を有効化</button></form>)",
		visit.get("/api/push/vapid-public-key").at("publicKey").as_string());
}

void add_notice_settings_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/test", test);
	screens.act(path + "/{id}/remove", remove);
}

}
