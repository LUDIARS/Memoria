// Domain: memo-and-diary
#include "diary/material_text.hpp"

#include <array>
#include <cmath>
#include <string_view>
#include <utility>
#include <vector>

#include <lapilli/js_math.hpp>

#include "diary/stored_time.hpp"
#include "js/coerce.hpp"

namespace memoria::server::diary {

using lapilli::js_math::js_round;
using lapilli::js_math::js_to_fixed;
using portus::Json;

namespace {

constexpr std::array<std::pair<std::string_view, std::string_view>, 8> kKindLabels = { {
	{ "game", "🎮 ゲーム" }, { "work", "💼 仕事" }, { "browser", "🌐 ブラウザ" }, { "messaging", "💬 メッセージ" },
	{ "media", "🎬 メディア" }, { "creative", "🎨 クリエイティブ" }, { "other", "❓ その他" }, { "unknown", "❔ 未分類" },
} };

//${value}
std::string shown(const Json& value) {
	return js::to_string(value);
}

std::string join(const std::vector<std::string>& parts, std::string_view separator) {
	std::string out;
	for (const std::string& part : parts) {
		if (!out.empty()) out += separator;
		out += part;
	}
	return out;
}

std::string kind_label(const std::string& kind) {
	for (const auto& [name, label] : kKindLabels) {
		if (name == kind) return std::string(label);
	}
	return kind;
}

std::string duration_text(const Json& minutes) {
	return diary::duration_text(minutes.as_number());
}

//"2026-01-02T03:04:05.678Z" → "2026-01-02 03:04:05"
std::string plain_time(const Json& time) {
	constexpr std::size_t kSecondsEnd = 19;
	std::string text = time.as_string();
	if (const std::size_t at = text.find('T'); at != std::string::npos) text[at] = ' ';
	return text.substr(0, kSecondsEnd);
}

//正の数にだけ + を付ける
std::string signed_text(const Json& difference) {
	return (difference.as_number() > 0 ? "+" : "") + shown(difference);
}

std::string additions_text(const Json& additions) {
	std::vector<std::string> names;
	for (const Json& addition : additions.items()) {
		const Json& calories = addition.at("calories");
		names.push_back("＋" + addition.at("name").as_string() + (calories.is_number() ? " " + shown(calories) + "kcal" : ""));
	}
	return names.empty() ? "" : " (追加: " + join(names, ", ") + ")";
}

std::string meal_text(const Json& meal) {
	const std::string& description = meal.at("description").as_string();
	const std::string& place = meal.at("location_label").as_string();
	const Json& calories = meal.at("total_calories");
	return "- " + shown_clock(meal.at("eaten_at").as_string()) + " " + (description.empty() ? "(未記入)" : description) + " — "
		+ (calories.is_number() ? shown(calories) + " kcal" : "— kcal") + (place.empty() ? "" : " @ " + place) + additions_text(meal.at("additions"));
}

//小数 1 桁まで
std::string nutrient_text(const Json& nutrients, const char* name, const char* unit) {
	const Json& amount = nutrients.at(name);
	return amount.is_number() && std::isfinite(amount.as_number()) ? shown(js_round(amount.as_number() * 10) / 10) + unit : "—";
}

}

std::string duration_text(double minutes) {
	constexpr double kHour = 60;
	if (!std::isfinite(minutes) || minutes <= 0) return "0m";
	if (minutes < kHour) return shown(minutes) + "m";
	const double rest = std::fmod(minutes, kHour);
	const std::string hours = shown(std::floor(minutes / kHour)) + "h";
	return rest == 0 ? hours : hours + " " + shown(rest) + "m";
}

std::string played_span(const Json& game) {
	const std::string start = written_clock(game.at("first_at").as_string());
	const std::string end = written_clock(game.at("last_at").as_string());
	return !start.empty() && !end.empty() && start != end ? " (" + start + "〜" + end + ")" : "";
}

std::string apps_text(const Json& apps) {
	const Json::Array& top = apps.at("top").items();
	if (top.empty()) return "(アプリ使用記録なし)";
	const Json& active = apps.at("active_minutes");
	//入力の時間を記録していなければ、0 分と書かずに黙っておく
	std::string out = "合計フォアグラウンド時間: " + duration_text(apps.at("total_minutes")) + (active.is_null() ? "" : " (入力アクティブ: " + duration_text(active) + ")");
	std::vector<std::string> kinds;
	for (const Json& kind : apps.at("by_kind").items()) {
		if (kind.at("minutes").as_number() >= 1) kinds.push_back(kind_label(kind.at("kind").as_string()) + " " + duration_text(kind.at("minutes")));
	}
	if (!kinds.empty()) out += "\nカテゴリ別: " + join(kinds, " / ");
	out += "\n上位アプリ:";
	for (const Json& app : top) {
		const std::string& kind = app.at("kind").as_string();
		const double active_minutes = app.at("active_minutes").as_number();
		const bool has_idle_time = active_minutes > 0 && active_minutes != app.at("minutes").as_number();
		out += "\n- " + kind_label(kind.empty() ? "unknown" : kind) + " " + app.at("display_name").as_string() + ": " + duration_text(app.at("minutes"))
			+ (has_idle_time ? " (入力 " + diary::duration_text(active_minutes) + ")" : "");
	}
	return out;
}

std::string games_text(const Json& games) {
	const Json::Array& items = games.at("items").items();
	if (items.empty()) return "(プレイ記録なし)";
	std::string out = "合計プレイ時間: " + duration_text(games.at("total_minutes")) + " (Steam playtime_forever の delta)";
	for (const Json& game : items) out += "\n- 🎮 " + game.at("name").as_string() + ": " + duration_text(game.at("minutes")) + played_span(game);
	return out;
}

std::string gps_text(const Json& gps) {
	if (gps.at("points").as_number() == 0) return "(GPS 記録なし)";
	std::vector<std::string> devices;
	for (const Json& device : gps.at("devices").items()) devices.push_back(device.as_string());
	std::string out = "- 記録点数: " + shown(gps.at("points")) + " 点 (デバイス: " + (devices.empty() ? "不明" : join(devices, ", ")) + ")\n- 概算移動距離: 約 "
		+ js_to_fixed(gps.at("distance_meters").as_number() / 1000, 2) + " km";
	if (const Json::Array& hours = gps.at("hours").items(); !hours.empty()) {
		out += "\n- アクティブ時間帯: " + shown(hours.front()) + ":00〜" + shown(hours.back()) + ":00 のあいだ";
	}
	const Json::Array& latitudes = gps.at("bbox").at("lat").items();
	const Json::Array& longitudes = gps.at("bbox").at("lon").items();
	if (latitudes.size() == 2 && longitudes.size() == 2) {
		out += "\n- 範囲: 緯度 " + shown(latitudes[0]) + "〜" + shown(latitudes[1]) + " / 経度 " + shown(longitudes[0]) + "〜" + shown(longitudes[1]);
	}
	const Json& middle = gps.at("midpoint");
	if (!middle.is_null()) out += "\n- 中心付近 (" + shown(middle.at("lat")) + ", " + shown(middle.at("lon")) + ")";
	return out;
}

std::string downtimes_text(const Json& downtimes) {
	constexpr double kMinuteMs = 60'000;
	if (downtimes.items().empty()) return "(なし)";
	std::vector<std::string> lines;
	for (const Json& block : downtimes.items()) {
		lines.push_back("- " + plain_time(block.at("from")) + " 〜 " + plain_time(block.at("to")) + " (" + shown(js_round(block.at("duration_ms").as_number() / kMinuteMs))
			+ " 分間 Memoria サーバ停止 → アクセスログ取得なし)");
	}
	return join(lines, "\n");
}

std::string calories_text(const Json& balance) {
	if (balance.is_null()) return "(ユーザプロファイル未設定 — 設定 → AI / 連携 で年齢 / 性別 / 体重 / 身長 / 活動レベルを入れてください)";
	const Json& profile = balance.at("profile");
	std::string out = std::string("プロファイル: ") + (profile.at("sex").as_string() == "male" ? "男性" : "女性") + " / " + shown(profile.at("age")) + "歳 / "
		+ shown(profile.at("weight_kg")) + "kg / " + shown(profile.at("height_cm")) + "cm / 活動 " + profile.at("activity_level").as_string()
		+ "\n基礎代謝 (BMR): 約 " + shown(balance.at("bmr")) + " kcal"
		+ "\n適正カロリー (TDEE = BMR × 活動係数): 約 " + shown(balance.at("tdee")) + " kcal"
		+ "\n軌跡からの歩行消費: 約 " + shown(balance.at("walking_kcal")) + " kcal"
		+ "\n1 日消費 (BMR + 歩行): 約 " + shown(balance.at("expenditure_total")) + " kcal";
	if (balance.at("intake").is_null()) return out + "\n摂取カロリー: (食事の記録なし)";
	return out + "\n摂取カロリー (食事合計): 約 " + shown(balance.at("intake")) + " kcal"
		+ "\n摂取 - 適正: " + signed_text(balance.at("diff_vs_target")) + " kcal"
		+ "\n摂取 - 消費 (収支): " + signed_text(balance.at("diff_vs_expenditure")) + " kcal (プラス = 余剰、 マイナス = 不足)";
}

std::string meals_text(const Json& metrics) {
	std::vector<std::string> lines;
	for (const Json& meal : metrics.at("meals").items()) lines.push_back(meal_text(meal));
	if (lines.empty()) return "(食事の記録なし)";
	if (const Json& total = metrics.at("meals_total_calories"); total.is_number()) lines.push_back("総カロリー (推定): 約 " + shown(total) + " kcal");
	if (const Json& nutrients = metrics.at("meals_nutrients"); !nutrients.is_null()) {
		lines.push_back("栄養素合計 (推定): P " + nutrient_text(nutrients, "protein_g", "g") + " / F " + nutrient_text(nutrients, "fat_g", "g") + " / C " + nutrient_text(nutrients, "carbs_g", "g")
			+ " / 食物繊維 " + nutrient_text(nutrients, "fiber_g", "g") + " / 糖質 " + nutrient_text(nutrients, "sugar_g", "g") + " / 塩分 " + nutrient_text(nutrients, "sodium_mg", "mg"));
		if (const Json& label = metrics.at("meals_pfc_label"); label.is_string()) lines.push_back("PFC バランス: " + label.as_string());
		lines.push_back("※ 栄養素は写真 + 食品名から AI が推定した概数。 厳密な値ではない。");
	}
	return join(lines, "\n");
}

}
