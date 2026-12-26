// Domain: environment-sensing
#include "meals/analysis.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string_view>
#include <vector>

#include <lapilli/js_math.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm/reply_json.hpp"

namespace memoria::server::meals {

using portus::Json;

namespace {

constexpr int kPhotoTimeoutMs = 90'000;
constexpr int kCalorieTimeoutMs = 60'000;
constexpr std::size_t kPhotoReplyInError = 300;
constexpr std::size_t kCalorieReplyInError = 200;

std::string photo_prompt(const std::filesystem::path& photo) {
	return R"text(次の食事写真を見て、 食事内容を JSON 1 オブジェクトで返してください。
前後の説明文 / コードフェンス / コメントは禁止です。

写真: @)text" + shared::utf8_from_path(photo) + R"text(

スキーマ:
{
  "description": "ひと言での食事内容 (例: 'カレーライスとサラダ')",
  "calories": <推定総カロリー (数値, kcal)>,
  "items": [
    {"name": "個別の料理名", "calories": <推定 kcal>}
  ],
  "nutrients": {
    "protein_g":  <タンパク質 (g)>,
    "fat_g":      <脂質 (g)>,
    "carbs_g":    <炭水化物 (g)>,
    "fiber_g":    <食物繊維 (g)>,
    "sugar_g":    <糖質 (g)>,
    "sodium_mg":  <塩分 (mg、 食塩相当量で構わない)>
  }
}

不明な値: description は推測 (例 "料理 (推定不可)")、 数値は null。
食事以外の写真: description="食事ではない", calories=null, items=[], nutrients は全 null。)text";
}

std::string calorie_prompt(std::string_view food_name) {
	return "食品名: " + std::string(food_name) + R"text(

上記の食品の標準的な 1 食分 / 1 個分のカロリーと主要栄養素を推定してください。
一般的なレシピサイト・栄養データベースの値を参考にした概数で構いません。

返答は **次の JSON 1 オブジェクトだけ** にしてください (前後の説明 / コードフェンス禁止):
{
  "calories": <推定 kcal (数値) または null>,
  "serving": "想定する分量 (例: \"1 杯 (200g)\", \"1 個\", \"1 食分\")",
  "confidence": "high | medium | low",
  "nutrients": {
    "protein_g":  <タンパク質 (g) または null>,
    "fat_g":      <脂質 (g) または null>,
    "carbs_g":    <炭水化物 (g) または null>,
    "fiber_g":    <食物繊維 (g) または null>,
    "sugar_g":    <糖質 (g) または null>,
    "sodium_mg":  <塩分 (mg) または null>
  }
}

一般的な食品でない / 推定不能なら calories を null、 confidence を low、 nutrients は全 null。)text";
}

//what は失敗の文に出す名前。reply_units は、その文に付ける返事の長さ
Json read_reply(const std::string& reply, std::string_view what, std::size_t reply_units) {
	try {
		return llm::parse_fenced(reply);
	} catch (const std::exception& error) {
		throw std::runtime_error(std::string(what) + " output is not JSON: " + error.what() + "\nRaw (first " + std::to_string(reply_units) + "): " + js::slice_units(reply, reply_units));
	}
}

Json rounded_or_null(const Json& value) {
	return value.is_number() && std::isfinite(value.as_number()) ? Json(lapilli::js_math::js_round(value.as_number())) : Json();
}

//0 以上の数だけを、小数 1 桁で残す
Json read_nutrients(const Json& value) {
	Json out = Json::object();
	bool has_any = false;
	for (const char* name : { "protein_g", "fat_g", "carbs_g", "fiber_g", "sugar_g", "sodium_mg" }) {
		const Json& amount = value.at(name);
		const bool is_usable = amount.is_number() && std::isfinite(amount.as_number()) && amount.as_number() >= 0;
		out.set(name, is_usable ? Json(lapilli::js_math::js_round(amount.as_number() * 10) / 10) : Json());
		has_any = has_any || is_usable;
	}
	return has_any ? out : Json();
}

Json read_items(const Json& value) {
	Json out = Json::array();
	for (const Json& item : value.items()) {
		if (!item.at("name").is_string()) continue;
		out.push_back(Json::object({ { "name", item.at("name") }, { "calories", rounded_or_null(item.at("calories")) } }));
	}
	return out;
}

}

PhotoAnalysis analyze_photo(llm::Runner& llm, const std::filesystem::path& photo, const runtime::StopFlag& stop) {
	const auto started = std::chrono::steady_clock::now();
	std::string reply;
	try {
		reply = llm.run({ .task = llm::Task::meal_vision, .prompt = photo_prompt(photo), .tools = { "Read" }, .timeout_ms = kPhotoTimeoutMs, .stop = stop });
	} catch (const std::exception&) {
		if (std::chrono::steady_clock::now() - started >= std::chrono::milliseconds(kPhotoTimeoutMs)) throw std::runtime_error("vision timeout");
		throw;
	}
	const Json answer = read_reply(reply, "vision", kPhotoReplyInError);
	return {
		.description = js::property(answer, "description").as_string(),
		.calories = rounded_or_null(answer.at("calories")),
		.items = read_items(answer.at("items")),
		.nutrients = read_nutrients(answer.at("nutrients")),
	};
}

CalorieEstimate estimate_calories(llm::Runner& llm, const std::string& food_name, const runtime::StopFlag& stop) {
	const std::string_view name = portus::ecma_trim(food_name);
	if (name.empty()) return {};
	const std::string reply = llm.run({ .task = llm::Task::meal_calorie, .prompt = calorie_prompt(name), .tools = {}, .timeout_ms = kCalorieTimeoutMs, .stop = stop });
	const Json answer = read_reply(reply, "calorie", kCalorieReplyInError);
	const Json calories = rounded_or_null(js::property(answer, "calories"));
	return { calories.is_null() ? std::nullopt : std::optional(calories.as_number()), read_nutrients(answer.at("nutrients")) };
}

}
