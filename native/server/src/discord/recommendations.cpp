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
	const Json made = maker.make({});
	const Json::Array& items = made.items();
	if (items.empty()) return "おすすめは見つかりませんでした";
	std::string text = "🎯 おすすめ";
	for (std::size_t i = 0; i < std::min(items.size(), kMaxTitles); ++i) text += "\n" + std::to_string(i + 1) + ". " + items[i].at("title").as_string();
	return text;
}

Json recommend_and_post(const Desk& desk, const RecommendationMaker& maker, chains::Step& step) {
	const chains::Part making{ .name = "recommend", .failure = "llm-failed", .effect = portus::UnitEffect::committed };
	const chains::Part posting{ .name = "posts", .failure = "discord-unavailable", .after = "recommend", .effect = portus::UnitEffect::committed };
	step.plan(making);
	step.plan(posting);
	const Json items = step.run(making, [&](chains::Step& unit) {
		try {
			Json made = maker.make(unit.stop());
			unit.result(Json::object({ { "items", made.items().size() } }));
			return made;
		} catch (const runtime::Stopped&) {
			if (unit.is_cancelled()) maker.cancel();
			throw;
		}
	});
	const std::size_t posted = step.run(posting, [&](chains::Step& unit) {
		//片方の種類に偏らないよう、交互に並べる
		const std::vector<const Json*> stuck = first_of_axis(items, kStuck);
		const std::vector<const Json*> missing = first_of_axis(items, kMissing);
		std::size_t number = 0;
		std::size_t sent = 0;
		for (std::size_t i = 0; i < std::max(stuck.size(), missing.size()); ++i) {
			if (i < stuck.size()) sent += post(desk, "recommend", shown(*stuck[i], ++number)) ? 1 : 0;
			if (i < missing.size()) sent += post(desk, "recommend", shown(*missing[i], ++number)) ? 1 : 0;
		}
		if (sent == 0 && number > 0) throw chains::Failure("discord-unavailable", true, "1 つも投稿できませんでした", portus::UnitEffect::unknown);
		unit.result(Json::object({ { "posted", sent }, { "failed", number - sent } }));
		return sent;
	});
	return Json::object({ { "items", items.items().size() }, { "posted", posted } });
}

PostedRecommendations post_recommendations(const Desk& desk, const RecommendationMaker& maker, chains::Ledger& ledger) {
	if (const std::optional<std::string> reason = maker.why_unavailable()) {
		desk.log.warn("[discord recommend] skip: " + *reason);
		return {};
	}
	try {
		const Json done = ledger.run_here(kRecommendationLane, kPostTarget, [&](chains::Step& step) { return recommend_and_post(desk, maker, step); });
		return { true, static_cast<std::size_t>(done.at("posted").as_number()) };
	} catch (const std::exception& error) {
		desk.log.warn(std::string("[discord recommend] generation failed: ") + error.what());
		return {};
	}
}

}
