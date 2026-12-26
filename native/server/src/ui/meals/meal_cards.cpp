// Domain: web-frontend
#include "ui/meals/meal_cards.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <portus/util.hpp>

#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/maps/place_fields.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::meal_screen {

using portus::Json;

namespace {

constexpr std::string_view kWaitingRefresh = "4";
constexpr std::int64_t kWaitingMs = 30 * 60 * 1000;		//答えの来なかったものを、いつまでも取り直さない
constexpr std::size_t kPageSize = 100;
constexpr std::size_t kCheckedForFailures = 5;
constexpr std::ptrdiff_t kFailuresToTell = 2;
constexpr int kPlaceDigits = 4;

std::string calorie_text(const Json& calories) {
	return calories.is_number() ? plain(calories) + " kcal" : "— kcal";
}

Json total_calories(const Json& meal, const Json& additions) {
	const Json base = calories_of(meal);
	if (base.is_null() && additions.items().empty()) return {};
	double total = base.as_number(0);
	for (const Json& addition : additions.items()) total += addition.at("calories").as_number(0);
	return Json(total);
}

bool is_waiting(const Json& meal, const Json& additions) {
	const bool lacks_answer = meal.at("ai_status") == Json("pending")
		|| std::ranges::any_of(additions.items(), [](const Json& addition) { return addition.at("calories").is_null(); });
	const std::optional<std::int64_t> changed = js::parse_utc(meal.at("updated_at").as_string());
	return lacks_answer && changed && portus::now_ms() - *changed < kWaitingMs;
}

std::string shown_description(const Json& meal) {
	if (std::string written = description_of(meal); !written.empty()) return written;
	const std::string& status = meal.at("ai_status").as_string();
	return status == "pending" ? "解析中…" : status == "error" ? "解析失敗" : "(未記入)";
}

Html status_badge(const Json& meal) {
	const std::string& status = meal.at("ai_status").as_string();
	if (status == "pending") return badge("解析中", "busy");
	if (status == "error") return badge("解析失敗", "bad");
	return {};
}

Html photo(const Json& meal, const std::string& id) {
	if (meal.at("photo_path").as_string().empty()) return html(R"(<div class="meal-photo none">📝<small>写真なし</small></div>)");
	return html(R"(<a class="meal-photo" href="/api/meals/{}/photo" target="_blank" rel="noopener"><img src="/api/meals/{}/photo" loading="lazy" alt="食事の写真"></a>)", id, id);
}

Html place(const Json& meal) {
	const Json& lat = meal.at("lat");
	const Json& lon = meal.at("lon");
	const std::string& label = meal.at("location_label").as_string();
	if (!lat.is_number() || !lon.is_number()) return html(R"(<span>{}</span>)", label.empty() ? "場所不明" : label);
	const std::string spot = fixed(lat.as_number(), kPlaceDigits) + ", " + fixed(lon.as_number(), kPlaceDigits);
	return html(R"(<span>📍 {}</span> {})", label.empty() ? spot : label, maps_link(lat, lon, "↗ 地図"));
}

Html addition_row(const Json& addition, std::size_t index, const std::string& base, const std::string& card) {
	const std::string address = base + "/additions/" + std::to_string(index);
	return html(R"(<li><span>＋ {}</span> <b>{}</b> <span class="muted">{}</span><span class="grow"></span>
<a class="button ghost small" href="{}" data-part="popup">直す</a>{}</li>)",
		addition.at("name").as_string(), calorie_text(addition.at("calories")), addition.at("added_at").as_string().empty() ? "" : date_time(addition.at("added_at")), Link(address + "/edit"),
		action_button({ .action = address + "/delete", .label = "削除", .style = "danger small", .question = "この追加項目を削除しますか？", .part = card }));
}

Html addition_list(const Json& additions, const std::string& base, const std::string& card) {
	if (additions.items().empty()) return {};
	Html rows;
	std::size_t index = 0;
	for (const Json& addition : additions.items()) rows += addition_row(addition, index++, base, card);
	return html(R"(<ul class="meal-additions">{}</ul>)", rows);
}

Html card_actions(const Json& meal, const std::string& base, const std::string& id, const std::string& card) {
	const Html again = meal.at("photo_path").as_string().empty() ? Html() : action_button({ .action = base + "/reanalyze", .label = "🔄 再解析", .style = "ghost small", .part = card });
	return html(R"(<div class="actions"><a class="button ghost small" href="{}" data-part="popup">✏️ 編集</a><a class="button ghost small" href="{}" data-part="popup">➕ 追加で食べた</a>{}{}</div>)",
		Link(base + "/edit"), Link(base + "/additions/new"), again,
		action_button({ .action = base + "/delete", .label = "削除", .style = "danger small", .question = "この食事記録を削除しますか？", .part = "meal-" + id }));
}

//その日の始まりか終わりの、記録と同じ形 (UTC の ISO) の時刻
std::string day_edge(std::string_view date, const char* clock_text) {
	const std::optional<std::int64_t> at = js::parse_date(std::string(date) + clock_text);
	return at ? js::iso_string(static_cast<double>(*at)) : "";
}

Html failure_hint(const std::vector<Json>& meals) {
	const auto checked = static_cast<std::ptrdiff_t>(std::min(meals.size(), kCheckedForFailures));
	const auto failures = std::count_if(meals.begin(), meals.begin() + checked, [](const Json& meal) { return meal.at("ai_status") == Json("error"); });
	if (failures < kFailuresToTell) return {};
	return html(R"(<p class="panel">写真の解析が続けて失敗しています。<a href="/ui/settings/ai">設定 → AI / モデル</a> の「食事写真 解析」を確かめてください。</p>)");
}

}

std::string description_of(const Json& meal) {
	const std::string& corrected = meal.at("user_corrected_description").as_string();
	return corrected.empty() ? meal.at("description").as_string() : corrected;
}

Json calories_of(const Json& meal) {
	const Json& corrected = meal.at("user_corrected_calories");
	return corrected.is_null() ? meal.at("calories") : corrected;
}

Json additions_of(const Json& meal) {
	try {
		Json additions = Json::parse(meal.at("additions_json").as_string());
		return additions.is_array() ? additions : Json::array();
	} catch (const portus::JsonError&) {
		return Json::array();
	}
}

Following follow_analysis(const Visit& visit, const Json& meal) {
	return follow(visit, is_waiting(meal, additions_of(meal)), "meal-reanalyze", plain(meal.at("id")), kWaitingRefresh);
}

Html meal_card(const Json& meal, const Following& analysis) {
	const std::string id = plain(meal.at("id"));
	const std::string base = std::string(kPath) + "/" + id;
	const std::string card = "meal-" + id + "?";
	const Json additions = additions_of(meal);
	const std::string& note = meal.at("user_note").as_string();
	const std::string reason = meal.at("ai_status") == Json("error") ? meal.at("ai_error").as_string() : "";
	return html(R"(<article id="meal-{}" class="card meal" data-refresh="{}" data-chain="{}" data-from="{}">{}
<div class="meal-body"><div class="meal-head"><time>{}</time>{}</div>
<h3 class="written">{}</h3><p class="meal-facts"><b>{}</b> {}</p>{}{}{}{}</div></article>)",
		id, analysis.seconds, analysis.chains, base, photo(meal, id), date_time(meal.at("eaten_at")), status_badge(meal),
		shown_description(meal), calorie_text(total_calories(meal, additions)), place(meal),
		reason.empty() ? Html() : html(R"(<p class="failure">{}</p>)", reason), note.empty() ? Html() : html(R"(<p class="written">📝 {}</p>)", note),
		addition_list(additions, base, card), card_actions(meal, base, id, card));
}

Html meal_list(const Visit& visit, std::string_view date, std::size_t offset) {
	const std::string from = date.empty() ? "" : day_edge(date, "T00:00:00");
	const std::string to = date.empty() ? "" : day_edge(date, "T23:59:59.999");
	const Json page = visit.get(address("/api/meals", { { "from", from }, { "to", to }, { "limit", std::to_string(kPageSize) }, { "offset", std::to_string(offset) } }));
	const std::vector<Json>& meals = page.at("meals").items();
	const auto total = static_cast<std::size_t>(page.at("total").as_number());
	Html cards;
	for (const Json& meal : meals) cards += meal_card(meal, follow_analysis(visit, meal));
	const Html nothing = total > 0 ? Html() : empty_note(date.empty() ? "まだ食事の記録はありません。「📷 写真を追加」から登録してください。" : "この日の食事の記録はありません。");
	const std::size_t shown = offset + meals.size();
	return html(R"(<div id="meal-list">{}{}<div id="meal-cards" class="cards meals">{}</div>{}</div>)", failure_hint(meals), nothing, cards,
		more_bar({ .list = "meal-cards", .next = address(kPath, { { "date", date }, { "offset", std::to_string(shown) } }), .shown = shown, .total = total }));
}

}
