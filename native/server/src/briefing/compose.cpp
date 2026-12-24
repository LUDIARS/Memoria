// Domain: daily-briefing
#include "briefing/compose.hpp"

#include <algorithm>
#include <future>
#include <iterator>
#include <optional>
#include <utility>

#include <portus/util.hpp>

#include "weather/snapshots.hpp"

namespace memoria::server::briefing {

namespace {

constexpr double kMaxArticles = 8;
constexpr double kTasksPerStatus = 20;

std::vector<Section> weather_at(const std::optional<geo::Point>& at, const OpenData& outside) {
	const auto only_line = [](std::string line) { return std::vector<Section>{ { "weather", "🌤 天気", { std::move(line) } } }; };
	if (!at) return only_line("（位置情報が無いため天気を取得できません — 設定で固定座標か GPS を）");
	try {
		const weather::Forecast forecast = weather::fetch_forecast(*at, outside.env, outside.stop);
		return weather_sections(forecast, portus::now_ms());
	} catch (const std::exception& error) {
		return only_line(std::string("⚠️ 天気の取得に失敗しました（") + error.what() + "）");
	}
}

Section environment_at(const std::optional<geo::Point>& at, const OpenData& outside) {
	return at ? environment_section(*at, outside) : Section{ "environment", "🌫 空気質・紫外線", { "（位置情報が無いため取得できません）" } };
}

}

Briefing compose(const Materials& materials, const Settings& settings) {
	const std::optional<geo::Point> at = settings.fixed_location ? settings.fixed_location : materials.database.with(weather::latest_gps);
	const OpenData& outside = materials.outside;
	std::vector<std::future<std::vector<Section>>> parts;		//載せる順
	const auto gather = [&](bool is_wanted, auto make) {
		if (is_wanted) parts.push_back(std::async(std::launch::async, std::move(make)));
	};
	gather(settings.has_trains, [&] { return std::vector{ train_section(settings.train_lines, outside) }; });
	gather(settings.has_weather, [&] { return weather_at(at, outside); });
	gather(settings.has_environment, [&] { return std::vector{ environment_at(at, outside) }; });
	gather(settings.has_news, [&] {
		return std::vector{ news_section(settings.news_minutes, [&] {
			return materials.database.with([&](db::Database& db) { return materials.articles_within(db, settings.news_minutes, kMaxArticles); });
		}) };
	});
	gather(settings.has_tasks, [&] { return std::vector{ task_section([&] { return materials.unfinished_tasks(kTasksPerStatus); }) }; });
	gather(settings.has_disasters, [&] { return std::vector{ disaster_section(settings.warning_area, settings.min_quake_scale, outside) }; });

	std::vector<Section> sections;
	for (auto& part : parts) std::ranges::move(part.get(), std::back_inserter(sections));
	return { portus::now_ms(), std::move(sections) };
}

}
