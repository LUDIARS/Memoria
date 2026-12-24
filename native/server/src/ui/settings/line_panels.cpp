// Domain: web-frontend
#include "ui/settings/line_panels.hpp"

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/settings/presence_rules.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;

namespace {

std::string at(const char* action) {
	return std::string(presence_screen::kPath) + action;
}

}

Html line_panel(const Json& settings) {
	const bool has_token = settings.at("token_set").as_bool();
	Html fields = secret_field({ .name = "token", .label = "チャネルアクセストークン (長期)", .is_set = has_token });
	fields += text_field({ .name = "to", .label = "送り先 ID", .value = settings.at("to").as_string(), .placeholder = "U0123456789abcdef0123456789abcdef" });
	const Html clear = has_token ? action_button({ .action = at("/line/clear"), .label = "トークンを消す", .style = "danger", .question = "LINE のトークンを消しますか？ 知らせが LINE に届かなくなります。", .part = "line" }) : Html();
	return setting_form({ .id = "line", .title = "💬 LINE へ送る", .action = at("/line"),
		.fields = html(R"(<p class="muted">LINE Developers で Messaging API のチャネルを作り、長期のトークンと送り先を入れます。自分あての送り先は、チャネルの基本設定にある「あなたのユーザー ID」(U で始まる 33 文字) です。知らせの文は LINE に送られます。</p>{})", fields),
		.after = html(R"(<div class="actions">{}{}</div>)", action_button({ .action = at("/line/test"), .label = "試しに送る", .part = "line" }), clear) });
}

Html line_relay_panel(const Json& status, const IssuedRelay& issued) {
	const bool has_token = status.at("token_set").as_bool();
	Html shown;
	if (!issued.token.empty()) shown = shown_once(issued.token, "この値が見えるのは、今だけです。Concordia の LINE の設定 (Memoria) に入れてください。");
	if (!issued.link_code.empty()) shown = shown_once("つなぐ " + issued.link_code, "つなぎたい LINE のトークで、この文を送ってください。" + clock(issued.link_until) + " まで、1 回だけ使えます。");
	return html(R"(<section id="line-relay" class="panel"><h2>🔁 LINE から話しかける (Concordia 経由)</h2>
<p class="muted">LINE の公式アカウントは Concordia が受け、「タスク」「きょうのタスク」「にっき」などの Memoria あての発言だけを、ここへ渡します。トークンを作って Concordia に入れ、つなぎたいトークで「つなぐ」と 6 桁の数字を送ってください。</p>
<p>{} つながっているトーク {} 件</p>{}<div class="actions">{}{}{}</div></section>)",
		has_token ? badge("トークンあり", "good") : badge("トークンなし (止まっています)"), plain(status.at("linked_talks")), shown,
		action_button({ .action = at("/relay/token"), .label = has_token ? "トークンを作り直す" : "トークンを作る", .question = has_token ? "いまのトークンは使えなくなります。作り直しますか？" : "", .part = "line-relay" }),
		action_button({ .action = at("/relay/code"), .label = "「つなぐ」の数字を出す", .part = "line-relay" }),
		has_token ? action_button({ .action = at("/relay/clear"), .label = "トークンを消す", .style = "danger", .question = "中継のトークンを消しますか？ LINE からの発言が届かなくなります。", .part = "line-relay" }) : Html());
}

}
