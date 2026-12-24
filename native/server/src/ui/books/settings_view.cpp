// Domain: web-frontend
#include "ui/books/settings_view.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "ui/books/shelf_place.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::book_screen {

using portus::Json;

namespace {

constexpr std::array kWeekdays = std::to_array<Choice>({ { "0", "日曜" }, { "1", "月曜" }, { "2", "火曜" }, { "3", "水曜" }, { "4", "木曜" }, { "5", "金曜" }, { "6", "土曜" } });
constexpr std::array kNumbers = { "weeklyDay", "weeklyHour", "watchMinRating", "suggestionCount" };
constexpr std::array kSources = std::to_array<Choice>({ { "googleBooks", "Google Books" }, { "openbd", "openBD" }, { "ndl", "国会図書館サーチ" }, { "rakuten", "楽天ブックス" } });

Html number_field(std::string_view label, const char* name, const Json& config, int least, int most) {
	return html(R"(<label class="field">{}<input type="number" name="{}" value="{}" min="{}" max="{}" required></label>)", label, name, plain(config.at(name)), least, most);
}

}

Html import_form(const Visit& visit) {
	const Json state = visit.get(std::string(kApi) + "/import/state").at("state");
	const std::string& last = state.at("lastImportedOn").as_string();
	return html(R"(<details id="book-import" class="panel"><summary>読んだ本の記録を取り込む (年に 1 度)</summary>
<p>Amazon の「データのリクエスト」で書き出した CSV、Kindle の端末の My Clippings.txt、ブクログや読書メーターの CSV の中身を貼り付けてください。もう付けてある評価と感想は変わりません。</p>
<form class="foundation-form" method="post" action="/ui/books/import" data-part="book-import {}"><textarea name="text" rows="6" required placeholder="CSV か My Clippings.txt の中身" aria-label="取り込む記録"></textarea>
<div class="actions"><button data-while="取り込んでいます…">取り込む</button><span class="muted">{}</span></div></form></details>)",
		kShelfParts, last.empty() ? "まだ取り込んでいません" : "前の取り込み: " + last + " (" + plain(state.at("lastImportedCount")) + " 件)");
}

Html settings_form(const Json& config) {
	Html sources;
	for (const Choice& source : kSources) sources += html(R"(<label class="check"><input type="checkbox" name="{}" {}>{}</label>)", source.value, checked(config.at("sources").at(source.value).as_bool()), source.label);
	return html(R"(<details id="book-settings" class="panel"><summary>設定</summary><form class="foundation-form" method="post" action="/ui/books/settings" data-part="book-settings {}">
<label class="check"><input type="checkbox" name="enabled" {}>週に 1 度、新刊を見に行き、薦める本を選び直す</label>
<div class="book-numbers"><label class="field">曜日<select name="weeklyDay">{}</select></label>{}{}{}</div>
<h4>本を探す所</h4><div class="book-numbers">{}</div>
<label class="field">楽天のアプリ ID (売れ筋を見るときだけ)<input type="text" name="rakutenApplicationId" value="{}" autocomplete="off" maxlength="120"></label>
<div class="actions"><button data-while="保存中…">設定を保存</button></div></form></details>)",
		kShelfParts, checked(config.at("enabled").as_bool()), choices(kWeekdays, plain(config.at("weeklyDay"))), number_field("時刻 (時)", "weeklyHour", config, 0, 23), number_field("お気に入りとみなす評価 (★ いくつから)", "watchMinRating", config, 1, 5),
		number_field("薦める本の数", "suggestionCount", config, 1, 30), sources, config.at("rakutenApplicationId").as_string());
}

Json edited_config(const Form& form, Json config) {
	config.set("enabled", form.has("enabled"));
	for (const char* name : kNumbers) {
		if (const std::optional<double> number = form.number(name)) config.set(name, *number);
	}
	config.set("rakutenApplicationId", form.text("rakutenApplicationId"));
	Json sources = config.at("sources");
	for (const Choice& source : kSources) sources.set(std::string(source.value), form.has(source.value));
	config.set("sources", std::move(sources));
	return config;
}

}
