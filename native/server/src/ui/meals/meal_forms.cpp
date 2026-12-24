// Domain: web-frontend
#include "ui/meals/meal_forms.hpp"

#include <optional>
#include <stdexcept>
#include <string_view>

#include <portus/util.hpp>

#include "js/date_parse.hpp"
#include "ui/format.hpp"
#include "ui/maps/place_fields.hpp"
#include "ui/meals/meal_cards.hpp"

namespace memoria::server::ui::meal_screen {

using portus::Json;

namespace {

constexpr Flag kRequired{ "required" };

struct Fields {
	std::string description = {};
	std::string_view description_hint;
	bool needs_description = false;
	std::string eaten_at = {};
	std::string_view eaten_at_hint = {};
	std::string lat = {};
	std::string lon = {};
	std::string calories = {};
	std::string_view calories_hint = "空欄なら AI が推定します";
	bool has_map = false;
};

Html fields_part(const Fields& fields) {
	return html(R"(<label class="field">食事の内容 <textarea name="description" rows="2" placeholder="例: カレーライスとサラダ" {}>
{}</textarea><span class="muted">{}</span></label>
<label class="field">食べた時刻 <input type="datetime-local" name="eaten_at" value="{}"><span class="muted">{}</span></label>{}
<label class="field">カロリー (kcal) <input type="number" name="calories" inputmode="numeric" step="any" value="{}"><span class="muted">{}</span></label>)",
		kRequired(fields.needs_description), fields.description, fields.description_hint, fields.eaten_at, fields.eaten_at_hint,
		place_fields({ .lat = fields.lat, .lon = fields.lon, .place_name = "user_note", .has_map = fields.has_map }), fields.calories, fields.calories_hint);
}

Html note_part(const std::string& note) {
	return html(R"(<label class="field">補足メモ <textarea name="user_note" rows="2" placeholder="任意">
{}</textarea></label>)", note);
}

std::string now_for_input() {
	return input_time(Json(js::iso_string(static_cast<double>(portus::now_ms()))));
}

}

Html photo_form(bool has_map) {
	const Fields fields{ .description_hint = "空欄なら、AI が写真から読み取ります", .eaten_at_hint = "空欄なら、写真に書かれた日時 (無ければ今) にします", .has_map = has_map };
	return html(R"(<form class="foundation-form meal-form" method="post" action="/ui/meals/new/photo" enctype="multipart/form-data" data-part="meal-list" data-photo-form>
<p class="muted" data-progress></p><img class="meal-preview" alt="選んだ写真" data-preview hidden>
<label class="field" data-choose>写真 <input type="file" name="photo" accept="image/*" required></label>
{}<p class="muted">場所が空欄なら、写真か GPS の記録から入れます。</p>{}
<div class="actions"><button data-while="登録中…">登録</button><button class="ghost" type="button" data-skip hidden>この写真は登録しない</button></div></form>)",
		fields_part(fields), note_part(""));
}

Html manual_form(bool has_map) {
	const Fields fields{ .description_hint = "写真が無いので、必ず書いてください", .needs_description = true, .eaten_at = now_for_input(), .has_map = has_map };
	return html(R"(<form class="foundation-form meal-form" method="post" action="/ui/meals/new/manual" data-part="meal-list">{}{}
<div class="actions"><button data-while="登録中…">登録</button></div></form>)", fields_part(fields), note_part(""));
}

Html edit_form(const Json& meal, bool has_map) {
	const std::string id = plain(meal.at("id"));
	const bool has_photo = !meal.at("photo_path").as_string().empty();
	//写真か登録のときに入ったカロリーは、API が推定で書き換えない。推定が効くのは、それが無くて後から入った数だけ
	const bool has_first_calories = !meal.at("calories").is_null();
	const bool has_later_calories = !meal.at("user_corrected_calories").is_null();
	const Fields fields{
		.description = description_of(meal), .description_hint = has_photo ? "空欄にすると、AI が読み取った内容に戻ります" : "", .needs_description = !has_photo,
		.eaten_at = input_time(meal.at("eaten_at")), .lat = plain(meal.at("lat")), .lon = plain(meal.at("lon")),
		.calories = plain(calories_of(meal)), 
		.calories_hint = has_later_calories ? "空欄にすると、この数を取り消します" : has_first_calories ? "内容を直しても変わりません。違っていたら入れてください" : "空欄なら、内容を直したときに AI が推定します", .has_map = has_map,
	};
	const Html estimate = has_later_calories && !has_first_calories ? html(R"(<label class="check"><input type="checkbox" name="estimate" value="1" checked> 内容を直したら、カロリーも推定し直す</label>)") : Html();
	return html(R"(<form class="foundation-form meal-form" method="post" action="/ui/meals/{}/save" data-part="meal-{}?">{}{}{}
<div class="actions"><button data-while="保存中…">保存</button></div></form>)", id, id, fields_part(fields), estimate, note_part(meal.at("user_note").as_string()));
}

Html addition_form(const std::string& action, const std::string& card, const Json& addition) {
	return html(R"(<form class="foundation-form" method="post" action="{}" data-part="{}"><label class="field">食べたもの <input type="text" name="name" value="{}" placeholder="例: アイスクリーム" required></label>
<label class="field">カロリー (kcal) <input type="number" name="calories" inputmode="numeric" step="any" value="{}" placeholder="分からなければ空欄"></label>
<div class="actions"><button data-while="保存中…">{}</button></div></form>)",
		Link(action), card, addition.at("name").as_string(), plain(addition.at("calories")), addition.is_null() ? "追加" : "保存");
}

void require_whole_place(const Form& form) {
	if (form.number("lat").has_value() != form.number("lon").has_value()) throw std::invalid_argument("緯度と経度は、両方とも数で入れるか、両方とも空にしてください");
}

Json manual_body(const Form& form) {
	const std::string description = form.trimmed("description");
	if (description.empty()) throw std::invalid_argument("食事の内容を入力してください");
	require_whole_place(form);
	Json body = Json::object({ { "description", description } });
	if (const std::string at = form.trimmed("eaten_at"); !at.empty()) body.set("eaten_at", at);
	if (const auto lat = form.number("lat")) {
		body.set("lat", *lat);
		body.set("lon", form.number_or_null("lon"));
	}
	if (const auto calories = form.number("calories")) body.set("calories", *calories);
	if (const std::string note = form.trimmed("user_note"); !note.empty()) body.set("user_note", note);
	return body;
}

Json photo_corrections(const Form& form) {
	Json body = Json::object();
	if (const std::string description = form.trimmed("description"); !description.empty()) body.set("user_corrected_description", description);
	if (const auto calories = form.number("calories")) body.set("user_corrected_calories", *calories);
	return body;
}

Json changed_fields(const Form& form, const Json& meal) {
	require_whole_place(form);
	Json body = Json::object();
	const std::string description = form.trimmed("description");
	const bool is_new_description = description != description_of(meal);
	if (is_new_description) body.set("user_corrected_description", description);
	if (const std::string at = form.trimmed("eaten_at"); !at.empty() && at != input_time(meal.at("eaten_at"))) body.set("eaten_at", at);
	if (form.trimmed("lat") != plain(meal.at("lat")) || form.trimmed("lon") != plain(meal.at("lon"))) {
		body.set("lat", form.number_or_null("lat"));
		body.set("lon", form.number_or_null("lon"));
	}
	const std::string calories = form.trimmed("calories");
	if (!calories.empty() && calories != plain(calories_of(meal))) body.set("user_corrected_calories", form.number_or_null("calories"));
	else if (calories.empty() || (is_new_description && (meal.at("user_corrected_calories").is_null() || form.has("estimate")))) body.set("user_corrected_calories", nullptr);
	if (const std::string note = form.trimmed("user_note"); note != meal.at("user_note").as_string()) body.set("user_note", note);
	return body;
}

Json addition_body(const Form& form, bool is_new) {
	const std::string name = form.trimmed("name");
	if (name.empty()) throw std::invalid_argument("食べたものを入力してください");
	Json body = Json::object({ { "name", name } });
	const Json calories = form.number_or_null("calories");
	if (!is_new || !calories.is_null()) body.set("calories", calories);
	return body;
}

}
