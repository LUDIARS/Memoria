// Domain: web-frontend
#include "ui/ai/release_settings_view.hpp"

#include <string>

#include "ui/address.hpp"
#include "ui/ai/release_view.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/source_settings/source_config.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;
using source_settings::kNewSource;

namespace {

Html source_row(const Json& source) {
	return html(R"(<li><a href="{}" data-part="detail"><strong>{}</strong></a> {}<div class="muted">{}</div></li>)", Link(address(kReleaseSettingsPath, { { "source", source.at("id").as_string() } })), source.at("name").as_string(),
		source.at("enabled").as_bool() ? Html() : badge("休み", "plain"), source.at("url").as_string());
}

}

Html release_settings(const Json& config) {
	Html rows;
	for (const Json& source : config.at("sources").items()) rows += source_row(source);
	return html(R"(<p><a href="{}">◀ 更新クローラーへ戻る</a></p><section class="panel"><h2>巡回の設定</h2><form method="post" action="{}">
<label class="check"><input type="checkbox" name="enabled" value="1" {}> 毎日巡回する</label>
<div class="toolbar"><label>巡回する時刻 <input class="short" type="number" name="hour" min="0" max="23" value="{}" required> 時</label><label>サイトごとに出す版の数 <input class="short" type="number" name="versions" min="1" max="10" value="{}" required></label></div>
<div class="actions"><button data-while="保存中…">保存</button></div></form></section>
<div class="toolbar"><h3>監視するサイト ({})</h3><span class="grow"></span><a class="button ghost" href="{}" data-part="detail">+ サイトを追加</a></div>
<p class="muted">いちばん安定するのは GitHub Releases と RSS です。どちらも無い公式ページは、本文を AI に渡して版を読み取ります。JavaScript で描くページでは本文が取れず、失敗と出ます。</p>{}<ul class="rows">{}</ul>)",
		Link(std::string(kReleasePath)), Link(std::string(kReleaseSettingsPath)), checked(config.at("enabled").as_bool()), plain(config.at("refreshHour")), plain(config.at("versionsPerSource")),
		config.at("sources").items().size(), Link(address(kReleaseSettingsPath, { { "source", kNewSource } })), rows.empty() ? empty_note("監視するサイトがありません。") : Html(), rows);
}

Html release_source_editor(const Json& source, std::string_view id) {
	const bool is_new = id == kNewSource;
	const std::string action = std::string(kReleaseSettingsPath) + "/sources/" + path_part(id);
	const std::string& name = source.at("name").as_string();
	const Html form = html(R"(<form class="foundation-form" method="post" action="{}">
<label class="field">名前<input type="text" name="name" maxlength="80" value="{}" required></label>
<label class="field">種類<select name="kind">{}</select></label>
<label class="field">URL (GitHub はリポジトリ、RSS はフィード、公式ページは更新履歴のページ)<input type="url" name="url" value="{}" placeholder="https://github.com/owner/repo" required></label>
<label class="field">リリースノートの URL (「GitHub タグ」だけ。{} と {} を版の名前に置き換えます)<input type="text" name="notes" value="{}" placeholder="{}"></label>
<label class="field">見る版の絞り込み (正規表現。空なら全部)<input type="text" name="pattern" value="{}" placeholder="{}"></label>
<label class="check"><input type="checkbox" name="enabled" value="1" {}> 巡回する</label><div class="actions"><button data-while="保存中…">保存</button></div></form>)",
		Link(action + "/save"), name, choices(kReleaseKinds, source.at("kind").as_string()), source.at("url").as_string(), "{tag}", "{version}", source.at("notesUrlTemplate").as_string(), "https://raw.githubusercontent.com/owner/repo/{tag}/CHANGELOG.md",
		source.at("includePattern").as_string(), "^v\\d+\\.\\d+\\.\\d+$", checked(source.at("enabled").as_bool()));
	const Html erase = is_new ? Html() : html(R"(<div class="actions">{}</div>)", action_button({ .action = action + "/delete", .label = "監視をやめる", .style = "danger small", .question = "「" + name + "」を監視するサイトから外しますか？" }));
	return detail_panel(is_new ? "サイトを追加" : name, kReleaseSettingsPath, html("{}{}", form, erase));
}

}
