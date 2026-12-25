// Domain: discord-integration
#include "discord/recommendations.hpp"

#include <algorithm>
#include <exception>
#include <string_view>
#include <vector>

#include "js/text.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr std::size_t kMaxTitles = 5;
constexpr std::size_t kMaxPerAxis = 3;
constexpr std::string_view kStuck = "stagnation";
constexpr std::string_view kMissing = "news_antenna";

std::vector<const Json*> first_of_axis(const Json& items, std::string_view axis) {
	std::vector<const Json*> found;
	for (const Json& item : items.items()) {
		if (found.size() < kMaxPerAxis && item.at("axis").as_string() == axis) found.push_back(&item);
	}
	return found;
}

std::string cut(const Json& text, std::size_t units) {
	return js::slice_units(text.as_string(), units);
}

std::string shown(const Json& item, std::size_t number) {
	const char* const label = item.at("axis").as_string() == kStuck ? "停滞打開" : "不足補間";
	const std::string& title = item.at("title").as_string();
	std::string text = "**" + std::to_string(number) + ".** `" + label + "` " + js::slice_units(title.empty() ? item.at("url").as_string() : title, 80) + "\n" + cut(item.at("url"), 120);
	const std::string why = cut(item.at("why"), 150);
	const std::string value = cut(item.at("expected_value"), 80);
	if (!why.empty() || !value.empty()) text += "\n> " + why + (why.empty() || value.empty() ? "" : " — ") + value;
	return text;
}

}

std::string recommendations_text(const RecommendationMaker& maker) {
	if (const std::optional<std::string> reason = maker.why_unavailable()) return "おすすめ生成不可: " + *reason;
	const Json made = maker.make();
	const Json::Array& items = made.items();
	if (items.empty()) return "おすすめは見つかりませんでした";
	std::string text = "🎯 おすすめ";
	for (std::size_t i = 0; i < std::min(items.size(), kMaxTitles); ++i) text += "\n" + std::to_string(i + 1) + ". " + items[i].at("title").as_string();
	return text;
}

PostedRecommendations post_recommendations(const Desk& desk, const RecommendationMaker& maker) {
	if (const std::optional<std::string> reason = maker.why_unavailable()) {
		desk.log.warn("[discord recommend] skip: " + *reason);
		return {};
	}
	try {
		const Json items = maker.make();
		//片方の種類に偏らないよう、交互に並べる
		const std::vector<const Json*> stuck = first_of_axis(items, kStuck);
		const std::vector<const Json*> missing = first_of_axis(items, kMissing);
		std::size_t number = 0;
		std::size_t posted = 0;
		for (std::size_t i = 0; i < std::max(stuck.size(), missing.size()); ++i) {
			if (i < stuck.size()) posted += post(desk, "recommend", shown(*stuck[i], ++number)) ? 1 : 0;
			if (i < missing.size()) posted += post(desk, "recommend", shown(*missing[i], ++number)) ? 1 : 0;
		}
		return { posted > 0 || number == 0, posted };
	} catch (const std::exception& error) {
		desk.log.warn(std::string("[discord recommend] generation failed: ") + error.what());
		return {};
	}
}

}
