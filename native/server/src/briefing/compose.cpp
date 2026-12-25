// Domain: daily-briefing
#include "briefing/compose.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <utility>

#include <portus/util.hpp>

#include "chains/side_by_side.hpp"
#include "weather/snapshots.hpp"

namespace memoria::server::briefing {

using portus::Json;

namespace {

constexpr const char* kUnavailable = "source-unavailable";

constexpr double kMaxArticles = 8;
constexpr double kTasksPerStatus = 20;

std::vector<Section> weather_at(const std::optional<geo::Point>& at, const OpenData& outside) {
	const auto only_line = [](std::string line, bool is_failed) { return std::vector<Section>{ { "weather", "🌤 天気", { std::move(line) }, is_failed } }; };
	if (!at) return only_line("（位置情報が無いため天気を取得できません — 設定で固定座標か GPS を）", false);
	try {
		const weather::Forecast forecast = weather::fetch_forecast(*at, outside.env, outside.stop);
		return weather_sections(forecast, portus::now_ms());
	} catch (const std::exception& error) {
		return only_line(std::string("⚠️ 天気の取得に失敗しました（") + error.what() + "）", true);
	}
}

//節を 1 つか 2 つ作る単位
struct Part {
	const char* unit;
	const char* failure;
	std::function<std::vector<Section>()> make;
};

Section environment_at(const std::optional<geo::Point>& at, const OpenData& outside) {
	return at ? environment_section(*at, outside) : Section{ "environment", "🌫 空気質・紫外線", { "（位置情報が無いため取得できません）" } };
}

}

Briefing compose(const Materials& materials, const Settings& settings, chains::Step& step) {
	const std::optional<geo::Point> at = settings.fixed_location ? settings.fixed_location : materials.database.with(weather::latest_gps);
	const OpenData outside{ materials.outside.env, step.stop() };
	std::vector<Part> parts;		//載せる順
	const auto want = [&](bool is_wanted, const char* unit, const char* failure, std::function<std::vector<Section>()> make) {
		if (is_wanted) parts.push_back({ unit, failure, std::move(make) });
	};
	want(settings.has_trains, "trains", kUnavailable, [&] { return std::vector{ train_section(settings.train_lines, outside) }; });
	want(settings.has_weather, "weather", kUnavailable, [&] { return weather_at(at, outside); });
	want(settings.has_environment, "environment", kUnavailable, [&] { return std::vector{ environment_at(at, outside) }; });
	want(settings.has_news, "news", "storage-failed", [&] {
		return std::vector{ news_section(settings.news_minutes, [&] {
			return materials.database.with([&](db::Database& db) { return materials.articles_within(db, settings.news_minutes, kMaxArticles); });
		}) };
	});
	want(settings.has_tasks, "tasks", "actio-unavailable", [&] { return std::vector{ task_section([&] { return materials.unfinished_tasks(kTasksPerStatus); }) }; });
	want(settings.has_disasters, "disasters", kUnavailable, [&] { return std::vector{ disaster_section(settings.warning_area, settings.min_quake_scale, outside) }; });

	std::vector<std::vector<Section>> made(parts.size());
	chains::side_by_side(parts.size(), parts.size(), [&](std::size_t i) {
		(void)step.attempt({ .name = parts[i].unit, .failure = parts[i].failure }, [&](chains::Step& unit) {
			made[i] = parts[i].make();
			unit.result(Json::object({ { "sections", to_json(made[i]) } }));
			if (std::ranges::any_of(made[i], &Section::is_failed)) throw std::runtime_error("the section could not be read");		//理由は節の行にある
		});
	});
	std::vector<Section> sections;
	for (std::vector<Section>& part : made) std::ranges::move(part, std::back_inserter(sections));
	return { portus::now_ms(), std::move(sections) };
}

}
