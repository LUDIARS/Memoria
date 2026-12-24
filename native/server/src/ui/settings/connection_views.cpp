// Domain: web-frontend
#include "ui/settings/connection_views.hpp"

#include <cstddef>
#include <string_view>

#include "js/text.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui::connection_screen {

using portus::Json;

namespace {

std::string at(const char* action) {
	return std::string(kPath) + action;
}

Html probe_row(const Json& probe) {
	constexpr std::size_t kMaxBodyUnits = 80;
	const std::string& error = probe.at("error").as_string();
	if (!error.empty()) return html(R"(<li><code>{}</code> <span class="failure">{}</span></li>)", probe.at("name").as_string(), error);
	return html(R"(<li><code>{}</code> {} <span class="muted">{}</span></li>)", probe.at("name").as_string(),
		badge(plain(probe.at("status")), probe.at("ok").as_bool() ? "good" : "bad"), js::slice_units(probe.at("body").as_string(), kMaxBodyUnits));
}

std::string token_kind(const Json& format) {
	if (format.is_null()) return "";
	const std::string_view kind = format.at("fine_grained").as_bool() ? "fine-grained" : format.at("classic").as_bool() ? "classic" : "種類は不明";
	return std::string(kind) + " (" + plain(format.at("length")) + " 文字)";
}

Html github_check(const Json& answer) {
	if (answer.is_null()) return html(R"(<div id="github-check"></div>)");
	Html rows;
	for (const Json& probe : answer.at("probes").items()) rows += probe_row(probe);
	const std::string& scopes = answer.at("scopes").as_string();
	const std::string& error = answer.at("error").as_string();
	const std::string& hint = answer.at("hint").as_string();
	const Html result = answer.at("ok").as_bool()
		? html(R"(<p>{} {} として使えます{}</p>)", badge("使えます", "good"), answer.at("login").as_string(), scopes.empty() ? "" : " (scopes: " + scopes + ")")
		: html(R"(<p>{} {}</p><p>{}</p>)", badge("使えません", "bad"), error == "no token saved" ? "トークンがまだ保存されていません" : !error.empty() ? error : "status " + plain(answer.at("status")), hint);
	return html(R"(<div id="github-check">{}<p class="muted">{}</p><ul class="probes">{}</ul></div>)", result, token_kind(answer.at("token_format")), rows);
}

}

Html openai_panel(const Json& config) {
	Html fields = secret_field({ .name = "openai_api_key", .label = "API key", .is_set = config.at("openai_api_key_set").as_bool(), .placeholder = "sk-..." });
	fields += text_field({ .name = "openai_model", .label = "既定のモデル", .value = config.at("openai_model").as_string(), .placeholder = "モデルの ID" });
	return setting_form({ .id = "openai", .title = "🤖 OpenAI API", .action = at("/openai"), .fields = html(R"(<p class="muted">「AI / モデル」で OpenAI API を選んだときに使います。</p>{})", fields) });
}

Html github_panel(const Json& settings, const Json& checked_token) {
	Html fields = text_field({ .name = "github_user", .label = "ユーザ名", .value = settings.at("github_user").as_string(), .placeholder = "example" });
	fields += secret_field({ .name = "github_token", .label = "Personal access token (公開リポだけなら不要)", .is_set = settings.at("github_token_set").as_bool(), .placeholder = "ghp_..." });
	return setting_form({ .id = "github", .title = "🐙 GitHub", .action = at("/github"),
		.fields = html(R"(<p class="muted">日記のコミットと、プロジェクトの一覧で使います。どのリポを見るかは <a href="/ui/database/projects">データベース → プロジェクト</a> で決めます。</p>{}
<p class="muted">classic (<code>ghp_…</code>) がおすすめです。公開リポだけなら <code>public_repo</code>、非公開も見るなら <code>repo</code> を付けます。fine-grained は、組織の設定で使えないことがあります。</p>)", fields),
		.after = html(R"(<form class="actions" method="post" action="{}" data-part="github-check"><button class="ghost" data-while="確かめています…">保存してあるトークンを確かめる</button></form>{})", Link(at("/github/check")), github_check(checked_token)) });
}

Html track_drawing_panel(const Json& settings) {
	Html fields = number_field({ .name = "decimate_meters", .label = "間引く距離 (m)。0 なら、全部の点を描く", .value = plain(settings.at("decimate_meters")), .min = "0", .max = "1000", .step = "any", .placeholder = "0" });
	fields += check_field("show_polyline", "点を線でつなぐ", settings.at("show_polyline").as_bool());
	return setting_form({ .id = "track-drawing", .title = "📐 軌跡の描き方", .action = at("/tracks"),
		.fields = html(R"(<p class="muted">位置が細かく揺れて見づらいときは、間引く距離を大きくします。</p>{})", fields) });
}

Html steam_panel(const Json& settings) {
	Html fields = secret_field({ .name = "steam_api_key", .label = "Steam Web API key", .is_set = settings.at("steam_api_key_set").as_bool(), .missing = "未設定 (この PC の Steam のファイルから読みます)" });
	fields += text_field({ .name = "steam_id", .label = "SteamID64 (17 桁)", .value = settings.at("steam_id").as_string(), .placeholder = "76561198..." });
	return setting_form({ .id = "steam", .title = "🎮 Steam (使うときだけ)", .action = at("/steam"),
		.fields = html(R"(<p class="muted">鍵が無くても、この PC に Steam が入っていれば記録できます。鍵は <a href="https://steamcommunity.com/dev/apikey" target="_blank" rel="noopener noreferrer">steamcommunity.com</a> で作れます (無料)。
プロフィールを公開にしていないと、何も返ってきません。</p>{})", fields) });
}

Html personality_panel(const Json& status, const std::string& new_token) {
	const bool is_on = status.at("enabled").as_bool();
	const bool has_token = status.at("hasToken").as_bool();
	Html token;
	if (is_on) {
		token = html(R"(<p>{}</p>{}<div class="actions">{}{}</div>)",
			has_token ? "トークン: " + date_only(status.at("issuedAt")) + " に発行、" + date_only(status.at("expiresAt")) + " に失効" : "トークンはまだありません。",
			new_token.empty() ? Html() : shown_once(new_token, "このトークンが見えるのは、今だけです。Voluptas の設定画面に貼り付けてください。"),
			action_button({ .action = at("/personality/token"), .label = has_token ? "🔑 発行し直す" : "🔑 トークンを発行", .question = has_token ? "いまのトークンは使えなくなります。発行し直しますか？" : "", .part = "personality" }),
			has_token ? action_button({ .action = at("/personality/revoke"), .label = "失効させる", .style = "danger", .question = "トークンを失効させますか？", .part = "personality" }) : Html());
	}
	return html(R"(<section id="personality" class="panel"><h2>🧭 Voluptas 連携 (性格の傾向)</h2>
<p class="muted">タスク・日記・活動の記録から計算した性格の傾向 (5 つの数) を、Voluptas のゲームの好みの診断へ渡します。渡すのは集計した数だけで、題名や本文は渡しません。はじめは切ってあります。</p>
<div class="actions">{}{}</div>{}</section>)",
		is_on ? badge("入", "good") : badge("切"),
		action_button({ .action = at("/personality"), .label = is_on ? "渡すのをやめる" : "渡せるようにする", .fields = { { "enabled", is_on ? "" : "on" } }, .part = "personality" }), token);
}

}
