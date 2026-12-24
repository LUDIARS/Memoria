// Domain: web-frontend
#include "ui/diary/day_health_view.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "ui/address.hpp"
#include "ui/chart.hpp"
#include "ui/diary/movement.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

struct Nutrient {
	const char* key;
	const char* label;
	const char* unit;
};
constexpr std::array kNutrients = std::to_array<Nutrient>({
	{ "protein_g", "P", "g" }, { "fat_g", "F", "g" }, { "carbs_g", "C", "g" }, { "fiber_g", "食物繊維", "g" }, { "sugar_g", "糖質", "g" }, { "sodium_mg", "塩分", "mg" },
});

std::string kcal(const Json& value) {
	return (value.is_number() ? grouped(value.as_number()) : std::string(kNothing)) + " kcal";
}

Html nutrient_labels(const Json& metrics) {
	const Json& nutrients = metrics.at("meals_nutrients");
	if (nutrients.is_null()) return {};
	Html out;
	for (const Nutrient& nutrient : kNutrients) {
		const Json& value = nutrients.at(nutrient.key);
		out += badge(std::string(nutrient.label) + " " + (value.is_number() ? grouped(value.as_number()) + nutrient.unit : std::string(kNothing)));
	}
	const std::string& balance = metrics.at("meals_pfc_label").as_string();
	if (!balance.empty()) out += badge("PFC " + balance, "good");
	return html(R"(<div class="labels">{}</div>)", out);
}

std::string additions_text(const Json& additions) {
	std::string out;
	for (const Json& addition : additions.items()) {
		const Json& calories = addition.at("calories");
		out += (out.empty() ? "＋" : ", ＋") + plain(addition.at("name")) + (calories.is_number() ? " " + grouped(calories.as_number()) + "kcal" : "");
	}
	return out;
}

Html meal_row(const Json& meal) {
	const std::string& description = meal.at("description").as_string();
	return html(R"(<li class="meal"><img src="/api/meals/{}/photo" loading="lazy" alt=""><div><strong>{}</strong> <span class="muted">{}</span><p>{} <span class="muted">{}</span></p></div></li>)",
		plain(meal.at("id")), clock(meal.at("eaten_at")), kcal(meal.at("total_calories")), description.empty() ? "(未記入)" : description, additions_text(meal.at("additions")));
}

Html meals_panel(const Json& metrics) {
	const Json& meals = metrics.at("meals");
	const Json& total = metrics.at("meals_total_calories");
	Html rows;
	for (const Json& meal : meals.items()) rows += meal_row(meal);
	const Html body = rows.empty() ? empty_note("この日の食事記録はなし")
		: html(R"(<p>{} <span class="muted">({} 食)</span></p>{}<ul class="plain-list">{}</ul>)", total.is_number() ? "合計 " + kcal(total) : std::string("カロリー未推定"), meals.items().size(), nutrient_labels(metrics), rows);
	return html(R"(<section class="panel"><div class="toolbar"><h3>🍽 食事</h3><span class="grow"></span><a href="/ui/meals">食事を開く</a></div>{}</section>)", body);
}

//摂った量との差。200 kcal を超えて離れていれば、色を付ける
Html difference(std::string_view label, const Json& value) {
	constexpr double kNearKcal = 200;
	const double amount = value.as_number();
	const std::string_view style = value.is_null() ? "" : amount > kNearKcal ? "over" : amount < -kNearKcal ? "under" : "near";
	return html(R"(<div class="amount {}"><span class="muted">{}</span><strong>{}{}</strong></div>)", style, label, amount > 0 ? "+" : "", kcal(value));
}

Html calories_panel(const Json& balance) {
	if (balance.is_null()) {
		return html(R"(<section class="panel"><h3>⚖️ カロリーの収支</h3><p class="muted">プロフィールがまだです。<a href="/ui/settings/profile">設定のプロフィール</a>に年齢・性別・体重・身長・活動の量を入れると、適正な量と消費を計算します。</p></section>)");
	}
	const Json& profile = balance.at("profile");
	const auto amount = [](std::string_view label, const std::string& value, const std::string& note) {
		return html(R"(<div class="amount"><span class="muted">{}</span><strong>{}</strong><span class="muted">{}</span></div>)", label, value, note);
	};
	Html amounts = amount("摂取", kcal(balance.at("intake")), "");
	amounts += amount("消費", kcal(balance.at("expenditure_total")), "基礎代謝 " + grouped(balance.at("bmr").as_number()) + " + 歩行 " + grouped(balance.at("walking_kcal").as_number()));
	amounts += amount("適正 (TDEE)", kcal(balance.at("tdee")), "");
	amounts += difference("摂取 − 適正", balance.at("diff_vs_target"));
	amounts += difference("摂取 − 消費", balance.at("diff_vs_expenditure"));
	return html(R"(<section class="panel"><h3>⚖️ カロリーの収支</h3><div class="amounts">{}</div><p class="muted">{} / {}歳 / {}kg / {}cm / 活動 {}</p></section>)", amounts,
		profile.at("sex") == Json("male") ? "男性" : "女性", plain(profile.at("age")), plain(profile.at("weight_kg")), plain(profile.at("height_cm")), profile.at("activity_level").as_string());
}

//作業場所ごとの時間。自宅は別に出す
std::string workplaces_text(const Json& by_place) {
	std::vector<std::pair<std::string, double>> places;
	for (const auto& [name, spent] : by_place.members()) {
		if (!name.contains("自宅") && !portus::to_lower(name).contains("home")) places.emplace_back(name, spent.as_number());
	}
	std::ranges::stable_sort(places, std::ranges::greater{}, &std::pair<std::string, double>::second);
	std::string out;
	for (const auto& [name, spent] : places) out += (out.empty() ? "" : " / ") + name + " " + minutes(spent);
	return out;
}

Html movement_panel(const Visit& visit, const std::string& date) {
	const Json points = visit.get(address("/api/locations", { { "date", date } })).at("points");
	if (points.items().empty()) return html(R"(<section class="panel"><h3>📍 移動と滞在 (GPS)</h3>{}</section>)", empty_note("この日は GPS の記録がありません。"));
	const Movement moved = movement_of(points);
	const Json stays = visit.get(address("/api/work-sessions", { { "date", date } })).at("tallies");
	const double home = stays.at("home_minutes").as_number();
	const double work = stays.at("workplace_minutes").as_number();
	const std::array bars = std::to_array<Bar>({
		{ .label = "🚶 歩き", .value = moved.walking_minutes, .text = minutes(moved.walking_minutes) },
		{ .label = "🚃 乗り物", .value = moved.riding_minutes, .text = minutes(moved.riding_minutes) },
		{ .label = "🏠 自宅", .value = home, .text = minutes(home) },
		{ .label = "🏢 作業場所", .value = work, .text = minutes(work) },
		{ .label = "⏸ 停止・不明", .value = std::max(0.0, moved.still_minutes - home - work), .text = minutes(std::max(0.0, moved.still_minutes - home - work)) },
	});
	return html(R"(<section class="panel"><div class="toolbar"><h3>📍 移動と滞在 (GPS)</h3><span class="grow"></span><a href="{}">軌跡を開く</a></div>{}<p class="muted">{}</p></section>)",
		Link(address("/ui/worklog/tracks", { { "date", date } })), bar_list(bars), workplaces_text(stays.at("by_workplace")));
}

}

Html health_view(const Visit& visit, const std::string& date, const Json& metrics) {
	return html(R"(<div class="materials">{}{}{}</div>)", meals_panel(metrics), calories_panel(metrics.at("caloric_balance")), movement_panel(visit, date));
}

}
