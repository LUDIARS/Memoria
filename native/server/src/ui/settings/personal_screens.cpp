// Domain: web-frontend
#include "ui/settings/personal_screens.hpp"

#include <array>
#include <string>

#include <portus/json.hpp>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kProfilePath = "/ui/settings/profile";
constexpr const char* kPrivacyPath = "/ui/settings/privacy";
constexpr const char* kLlmApi = "/api/llm/config";
constexpr const char* kPrivacyApi = "/api/privacy/settings";

constexpr std::array kSexes = std::to_array<Choice>({ { "", "(未選択)" }, { "male", "男性" }, { "female", "女性" } });
constexpr std::array kActivityLevels = std::to_array<Choice>({
	{ "sedentary", "座りがち (×1.2)" }, { "light", "軽い運動 (×1.375)" }, { "moderate", "ふつうの運動 (×1.55)" }, { "active", "活発 (×1.725)" }, { "very_active", "とても活発 (×1.9)" },
});

Html body_fields(const Json& profile) {
	Html fields = number_field({ .name = "age", .label = "年齢", .value = plain(profile.at("age")), .min = "1", .max = "120" });
	fields += html(R"(<label class="field">性別<select name="sex">{}</select></label>)", choices(kSexes, profile.at("sex").as_string()));
	fields += number_field({ .name = "weight_kg", .label = "体重 (kg)", .value = plain(profile.at("weight_kg")), .min = "20", .max = "300", .step = "any" });
	fields += number_field({ .name = "height_cm", .label = "身長 (cm)", .value = plain(profile.at("height_cm")), .min = "100", .max = "250", .step = "any" });
	fields += html(R"(<label class="field">運動の量<select name="activity_level">{}</select></label>)", choices(kActivityLevels, profile.at("activity_level").as_string()));
	return html(R"(<p class="muted">日記で、食べた量と使った量をくらべるのに使います。空のままだと、くらべません。</p><div class="fields">{}</div>)", fields);
}

Reply show_profile(Visit& visit) {
	const Json config = visit.get(kLlmApi).at("config");
	const Json privacy = visit.get(kPrivacyApi).at("settings");
	Html body = setting_form({ .id = "body-profile", .title = "🧍 からだのこと", .action = std::string(kProfilePath) + "/body", .fields = body_fields(config.at("user_profile")) });
	body += setting_form({ .id = "diary-memo", .title = "📝 日記にいつも添えるメモ", .action = std::string(kProfilePath) + "/memo",
		.fields = html(R"(<p class="muted">日記を作るたびに AI へ渡します。自分の役割・プロジェクトの背景・書き方の決まりなどを書いておくと、日記に反映されます。</p>
<label class="field">メモ<textarea name="diary_global_memo" rows="6" placeholder="例: 自分の役割は、エンジンとツールの開発。推測で書くときは、そう断って書く。">
{}</textarea></label>)", config.at("diary_global_memo").as_string()) });
	body += setting_form({ .id = "max-speed", .title = "🚶 移動中とみなす速さ", .action = std::string(kProfilePath) + "/speed",
		.fields = html(R"(<p class="muted">これより速く動いている点は、作業場所にいたとは数えません。通り過ぎただけの場所を拾わないためです。0 なら、速さでは見分けません。</p>{})",
			number_field({ .name = "workplace_max_speed_kmh", .label = "速さ (km/h)", .value = plain(privacy.at("workplace_max_speed_kmh")), .min = "0", .max = "200", .step = "any" })) });
	return visit.show({ .tab = "settings", .sub = "profile", .body = body, .styles = { "settings.css" } });
}

Reply save_body(Visit& visit) {
	const Form& form = visit.form();
	visit.send("PATCH", kLlmApi, Json::object({ { "user_profile", Json::object({
		{ "age", form.number_or_null("age") }, { "sex", form.text("sex") }, { "weight_kg", form.number_or_null("weight_kg") }, { "height_cm", form.number_or_null("height_cm") }, { "activity_level", form.text("activity_level") },
	}) } }));
	return visit.go(kProfilePath, "保存しました");
}

Reply save_memo(Visit& visit) {
	visit.send("PATCH", kLlmApi, Json::object({ { "diary_global_memo", visit.form().text("diary_global_memo") } }));
	return visit.go(kProfilePath, "保存しました。次の日記から使います");
}

Reply save_speed(Visit& visit) {
	Json body = Json::object();
	add_number(body, visit.form(), "workplace_max_speed_kmh");
	visit.send("PATCH", kPrivacyApi, body);
	return visit.go(kProfilePath, "保存しました");
}

Html record_fields(const Json& settings) {
	const auto check = [&](const char* name, const char* label) { return check_field(name, label, settings.at(name).as_bool()); };
	return html(R"({}{}{}{}<p class="muted">「表示する」を切ると、タブとデータが画面から消えます。記録そのものは残ります。</p>)",
		check("tracks_enabled", "🗺 軌跡を記録する"), check("tracks_visible", "🗺 軌跡のタブとデータを表示する"), check("meals_enabled", "🍽 食事を記録する"), check("meals_visible", "🍽 食事のタブとデータを表示する"));
}

Html workplace_fields(const Json& settings) {
	return html(R"({}{}<p class="muted">OwnTracks が 50 m おきに送るなら、50〜100 m が目安です。大きな建物の中で取りこぼすときは、100〜200 m に広げてください。
この距離より離れると、作業はそこで終わりとみなします。場所ごとに決めたいときは <a href="/ui/database/workplace">データベース → 作業場所</a> で半径を入れてください (そちらが先に効きます)。</p>)",
		check_field("workplace_geo_enabled", "📍 現在地から、いまの作業場所を決める", settings.at("workplace_geo_enabled").as_bool()),
		number_field({ .name = "workplace_match_radius_m", .label = "同じ場所とみなす距離 (m)", .value = plain(settings.at("workplace_match_radius_m")), .min = "20", .max = "2000" }));
}

Html reminder_fields(const Json& settings) {
	Html time = number_field({ .name = "tasks_reminder_hour", .label = "時", .value = plain(settings.at("tasks_reminder_hour")), .min = "0", .max = "23" });
	time += number_field({ .name = "tasks_reminder_minute", .label = "分", .value = plain(settings.at("tasks_reminder_minute")), .min = "0", .max = "59" });
	return html(R"({}<div class="fields narrow">{}</div>{}{})", check_field("tasks_reminder_enabled", "毎朝、残っているタスクを知らせる", settings.at("tasks_reminder_enabled").as_bool()), time,
		check_field("tasks_reminder_nuntius_enabled", "Nuntius にも送る", settings.at("tasks_reminder_nuntius_enabled").as_bool()),
		text_field({ .name = "tasks_reminder_nuntius_url", .label = "Nuntius の URL", .value = settings.at("tasks_reminder_nuntius_url").as_string(), .placeholder = "https://nuntius.example.com/notify" }));
}

Reply show_privacy(Visit& visit) {
	const Json settings = visit.get(kPrivacyApi).at("settings");
	Html body = setting_form({ .id = "records", .title = "🔒 記録と表示", .action = std::string(kPrivacyPath) + "/records", .fields = record_fields(settings), .reloads = true });
	body += setting_form({ .id = "workplace", .title = "🗺️ 作業場所", .action = std::string(kPrivacyPath) + "/workplace", .fields = workplace_fields(settings), .reloads = true });
	body += setting_form({ .id = "reminder", .title = "⏰ タスクの知らせ", .action = std::string(kPrivacyPath) + "/reminder", .fields = reminder_fields(settings) });
	//デスクトップ版の窓の中だけで、settings.js が出す
	body += html(R"(<section class="panel" id="desktop" hidden><h2>🖥 デスクトップアプリ</h2><label class="check"><input type="checkbox"><span>ログインしたときに、自動で起動する</span></label>
<p class="muted">窓を出さずに、常駐の印だけで動き始めます。窓の × を押しても動き続けるので、終わらせるときは常駐の印のメニューから選んでください。</p></section>)");
	return visit.show({ .tab = "settings", .sub = "privacy", .body = body, .styles = { "settings.css" }, .scripts = { "settings.js" } });
}

Reply save_records(Visit& visit) {
	visit.send("PATCH", kPrivacyApi, checks_of(visit.form(), { "tracks_enabled", "tracks_visible", "meals_enabled", "meals_visible" }));
	return visit.go(kPrivacyPath, "保存しました");
}

Reply save_workplace(Visit& visit) {
	Json body = checks_of(visit.form(), { "workplace_geo_enabled" });
	add_number(body, visit.form(), "workplace_match_radius_m");
	visit.send("PATCH", kPrivacyApi, body);
	return visit.go(kPrivacyPath, "保存しました");
}

Reply save_reminder(Visit& visit) {
	Json body = checks_of(visit.form(), { "tasks_reminder_enabled", "tasks_reminder_nuntius_enabled" });
	add_number(body, visit.form(), "tasks_reminder_hour");
	add_number(body, visit.form(), "tasks_reminder_minute");
	body.set("tasks_reminder_nuntius_url", visit.form().trimmed("tasks_reminder_nuntius_url"));
	visit.send("PATCH", kPrivacyApi, body);
	return visit.go(kPrivacyPath, "保存しました");
}

}

void add_personal_settings_screens(Screens& screens) {
	const std::string profile = kProfilePath;
	screens.show(profile, show_profile);
	screens.act(profile + "/body", save_body);
	screens.act(profile + "/memo", save_memo);
	screens.act(profile + "/speed", save_speed);

	const std::string privacy = kPrivacyPath;
	screens.show(privacy, show_privacy);
	screens.act(privacy + "/records", save_records);
	screens.act(privacy + "/workplace", save_workplace);
	screens.act(privacy + "/reminder", save_reminder);
}

}
