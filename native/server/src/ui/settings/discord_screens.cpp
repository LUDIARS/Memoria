#include "ui/settings/discord_screens.hpp"

#include <span>
#include <string>

#include <portus/json.hpp>

#include "ui/parts.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/settings/discord";
constexpr const char* kApi = "/api/discord/config";

struct Switch {
	const char* name;		//API での名前
	const char* label;
};
constexpr Switch kCaptures[] = {
	{ "captureMessage", "発言の本文" }, { "capturePresence", "オンラインの状態と、していること" }, { "captureVoice", "ボイスの出入り" }, { "captureReaction", "リアクション" },
};
constexpr Switch kActions[] = {
	{ "aiProcess", "発言の意図を AI で見分けて、自動で処理する" }, { "mentionNotify", "知らせるときに、自分をメンションする" }, { "announce", "知らせを #announce に投稿する" },
};
constexpr Switch kEntries[] = {
	{ "autoTask", "タスク (リマインダー付き)" }, { "autoMemo", "メモ" }, { "autoBookmark", "ブックマーク (URL を見つけたとき)" }, { "autoMeal", "食事 (画像を見つけたとき)" }, { "autoRecommend", "おすすめ (/recommend)" },
};
constexpr std::span<const Switch> kGroups[] = { kCaptures, kActions, kEntries };

Html switches(std::string_view title, std::span<const Switch> items, const Json& config) {
	Html out;
	for (const Switch& item : items) out += check_field(item.name, item.label, config.at(item.name).as_bool(true));
	return html(R"(<fieldset class="switches"><legend>{}</legend>{}</fieldset>)", title, out);
}

Html state_line(const Json& view) {
	if (view.at("ready").as_bool()) return html(R"(<p>{} 起動できます</p>)", badge("準備よし", "good"));
	const std::string& reason = view.at("reason").as_string();
	return html(R"(<p>{} {}</p>)", badge("止まっています"), reason == "disabled" ? "Bot は切ってあります" : reason);
}

Reply show(Visit& visit) {
	const Json view = visit.get(kApi);
	const Json& config = view.at("config");
	Html fields = state_line(view);
	fields += check_field("enabled", "Discord Bot を動かす", config.at("enabled").as_bool());
	fields += secret_field({ .name = "botToken", .label = "Bot Token", .is_set = view.at("token_set").as_bool(), .placeholder = "Bot Token を入力" });
	fields += html(R"(<div class="fields">{}{}</div>)", text_field({ .name = "selfUserId", .label = "自分のユーザー ID", .value = config.at("selfUserId").as_string(), .placeholder = "123456789012345678" }),
		text_field({ .name = "guildId", .label = "使うサーバーの ID", .value = config.at("guildId").as_string(), .placeholder = "123456789012345678" }));
	fields += switches("記録するもの", kCaptures, config);
	fields += switches("処理と知らせ", kActions, config);
	fields += switches("発言から自動で登録するもの", kEntries, config);
	const Html body = setting_form({ .id = "discord", .title = "🤖 Discord Bot", .action = kPath,
		.fields = html(R"(<p class="muted">Discord での発言を記録し、タスクやメモとして登録し、知らせを投稿します。Bot Token は環境変数 <code>MEMORIA_DISCORD_BOT_TOKEN</code> でも渡せます (ここに入れたほうが先に効きます)。
入り切りと Token は、Memoria を起動し直すと効きます。</p>{})", fields) });
	return visit.show({ .tab = "settings", .sub = "discord", .body = body, .styles = { "settings.css" } });
}

Reply save(Visit& visit) {
	const Form& form = visit.form();
	Json body = Json::object({ { "enabled", form.has("enabled") }, { "selfUserId", form.trimmed("selfUserId") }, { "guildId", form.trimmed("guildId") } });
	if (const std::string token = form.trimmed("botToken"); !token.empty()) body.set("botToken", token);
	for (const std::span<const Switch> group : kGroups) {
		for (const Switch& item : group) body.set(item.name, form.has(item.name));
	}
	visit.send("PATCH", kApi, body);
	return visit.go(kPath, "Discord の設定を保存しました");
}

}

void add_discord_settings_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.act(kPath, save);
}

}
