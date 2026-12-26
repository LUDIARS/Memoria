// Domain: web-frontend
#include "ui/meals/screens.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "js/coerce.hpp"
#include "meals/upload.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/maps/place_fields.hpp"
#include "ui/meals/meal_cards.hpp"
#include "ui/meals/meal_forms.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using meal_screen::kPath;

constexpr int kNotFound = 404;
constexpr double kMaxOffset = 1e9;

Html help() {
	return html(R"(<h3>🍽 食事</h3><h4>このタブで何ができるか</h4>
<p>食事の写真を入れると、AI が料理名・カロリー・栄養素を推定して記録します。</p>
<h4>使い方</h4><ul><li>「📷 写真を追加」で写真を選ぶと、1 枚ずつ確かめてから登録できます。いくつでも選べます</li>
<li>「✍️ 写真なしで追加」なら、食べたものの名前だけで登録できます</li>
<li>推定が違ったら「✏️ 編集」で直すか、「🔄 再解析」でもう一度読み取らせます</li>
<li>あとから食べたものは「➕ 追加で食べた」で 1 つずつ足せます</li></ul>
<p>設定 → 🧍 プロフィール で年齢・体重・活動レベルを入れると、その日の食べすぎや不足が日記に出ます。</p>)");
}

Reply show_page(const Visit& visit, const Html& body, const Html& popup = {}) {
	return visit.show({ .tab = "meals", .body = body, .popup = popup, .styles = { "maps.css", "meals.css" }, .scripts = { "place-picker.js", "meals.js" }, .help = help(), .outside = maps_outside(visit) });
}

//撮影の欄は、スマホではカメラがすぐ開く
Html tool_bar(const std::string& date) {
	return html(R"(<div class="toolbar"><label class="button">📷 写真を追加<input type="file" accept="image/*" multiple hidden data-photos></label>
<label class="button ghost">📸 撮影<input type="file" accept="image/*" capture="environment" hidden data-photos></label>
<noscript><a class="button" href="/ui/meals/new/photo">写真を 1 枚追加</a></noscript>
<a class="button ghost" href="/ui/meals/new/manual" data-part="popup">✍️ 写真なしで追加</a><span class="grow"></span>
<form class="day-filter" method="get" action="/ui/meals" data-auto><label>日付 <input type="date" name="date" value="{}"></label></form>
<a class="button ghost" href="/ui/meals">全部の日</a></div>)", date);
}

Html switched_off_note(const Json& settings) {
	if (!settings.at("meals_visible").as_bool(true)) return html(R"(<p class="panel">食事を表示しない設定です。<a href="/ui/settings/privacy">設定 → プライバシー / 表示</a> で変えられます。</p>)");
	if (!settings.at("meals_enabled").as_bool(true)) return html(R"(<p class="panel">食事を記録しない設定なので、登録や編集はできません。<a href="/ui/settings/privacy">設定 → プライバシー / 表示</a> で変えられます。</p>)");
	return {};
}

Reply show(Visit& visit) {
	const std::string date = visit.query("date");
	const double asked = js::to_number(Json(visit.query("offset")));
	const auto offset = static_cast<std::size_t>(std::isfinite(asked) ? std::clamp(asked, 0.0, kMaxOffset) : 0);
	const Json settings = visit.get("/api/privacy/settings").at("settings");
	return show_page(visit, html(R"({}{}{})", switched_off_note(settings), tool_bar(date), meal_screen::meal_list(visit, date, offset)));
}

std::string api_of(const Visit& visit) {
	return "/api/meals/" + path_part(visit.variable("id"));
}

std::string addition_api_of(const Visit& visit) {
	return api_of(visit) + "/additions/" + path_part(visit.variable("index"));
}

Json meal_of(const Visit& visit) {
	return visit.get(api_of(visit)).at("meal");
}

//札 1 枚だけの画面。解析を待つ札は、ここから取り直す
Reply show_one(Visit& visit) {
	const Json meal = meal_of(visit);
	return show_page(visit, html(R"(<div class="cards meals">{}</div><p><a href="/ui/meals">← 食事の一覧</a></p>)", meal_screen::meal_card(meal, meal_screen::follow_analysis(visit, meal))));
}

Reply show_popup(const Visit& visit, std::string_view title, const Html& form) {
	return show_page(visit, Html(), popup_box(title, kPath, form));
}

Reply show_photo_form(Visit& visit) {
	return show_popup(visit, "食事を登録", meal_screen::photo_form(has_maps_key(visit)));
}

Reply show_manual_form(Visit& visit) {
	return show_popup(visit, "食事を登録 (写真なし)", meal_screen::manual_form(has_maps_key(visit)));
}

Reply show_edit_form(Visit& visit) {
	const Json meal = meal_of(visit);
	return show_popup(visit, "食事を編集 #" + plain(meal.at("id")), meal_screen::edit_form(meal, has_maps_key(visit)));
}

Reply show_new_addition(Visit& visit) {
	const std::string id = plain(meal_of(visit).at("id"));
	return show_popup(visit, "追加で食べたもの", meal_screen::addition_form(std::string(kPath) + "/" + id + "/additions/new", "meal-" + id + "?", Json()));
}

Reply show_addition(Visit& visit) {
	const Json meal = meal_of(visit);
	const std::string id = plain(meal.at("id"));
	const Json additions = meal_screen::additions_of(meal);
	const double index = js::to_number(Json(visit.variable("index")));
	if (!(index >= 0 && index < static_cast<double>(additions.items().size())) || std::trunc(index) != index) throw Refused(kNotFound, "その品はもうありません");
	return show_popup(visit, "追加で食べたものを直す", meal_screen::addition_form(std::string(kPath) + "/" + id + "/additions/" + plain(Json(index)) + "/save", "meal-" + id + "?", additions.items()[static_cast<std::size_t>(index)]));
}

//一覧から押したならその一覧へ。フォームだけの画面 (JS が動かないとき) へは戻らない
Reply back_to_list(const Visit& visit, const std::string& notice) {
	const std::string opened = visit.opened_from(kPath);
	const bool is_list = opened == kPath || opened.starts_with(std::string(kPath) + "?");
	return visit.go(is_list ? opened : kPath, notice);
}

Reply add_photo(Visit& visit) {
	const Form& form = visit.form();
	if (!form.file("photo")) throw std::invalid_argument("写真を選んでください");
	meal_screen::require_whole_place(form);
	const Json added = visit.forward("POST", "/api/meals");
	if (const Json corrections = meal_screen::photo_corrections(form); !corrections.members().empty()) {
		visit.send("PATCH", "/api/meals/" + plain(added.at("meal").at("id")), corrections);
	}
	return back_to_list(visit, "登録しました");
}

Reply add_by_hand(Visit& visit) {
	visit.send("POST", "/api/meals/manual", meal_screen::manual_body(visit.form()));
	return back_to_list(visit, "登録しました");
}

Reply save(Visit& visit) {
	const Json changes = meal_screen::changed_fields(visit.form(), meal_of(visit));
	if (!changes.members().empty()) visit.send("PATCH", api_of(visit), changes);
	return back_to_list(visit, "保存しました");
}

Reply analyze_again(Visit& visit) {
	visit.send("POST", api_of(visit) + "/reanalyze");
	return back_to_list(visit, "もう一度解析します");
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return back_to_list(visit, "削除しました");
}

Reply add_addition(Visit& visit) {
	visit.send("POST", api_of(visit) + "/additions", meal_screen::addition_body(visit.form(), true));
	return back_to_list(visit, "追加しました");
}

Reply save_addition(Visit& visit) {
	visit.send("PATCH", addition_api_of(visit), meal_screen::addition_body(visit.form(), false));
	return back_to_list(visit, "保存しました");
}

Reply erase_addition(Visit& visit) {
	visit.send("DELETE", addition_api_of(visit));
	return back_to_list(visit, "削除しました");
}

}

void add_meal_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.show(path + "/new/photo", show_photo_form);
	screens.show(path + "/new/manual", show_manual_form);
	screens.show(path + "/{id}", show_one);
	screens.show(path + "/{id}/edit", show_edit_form);
	screens.show(path + "/{id}/additions/new", show_new_addition);
	screens.show(path + "/{id}/additions/{index}/edit", show_addition);
	screens.act(path + "/new/photo", add_photo, meals::kMaxUploadBytes);
	screens.act(path + "/new/manual", add_by_hand);
	screens.act(path + "/{id}/save", save);
	screens.act(path + "/{id}/reanalyze", analyze_again);
	screens.act(path + "/{id}/delete", erase);
	screens.act(path + "/{id}/additions/new", add_addition);
	screens.act(path + "/{id}/additions/{index}/save", save_addition);
	screens.act(path + "/{id}/additions/{index}/delete", erase_addition);
}

}
