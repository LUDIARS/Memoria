// Domain: activity-tracking
//xdotool の読み方と、入れる行は native/parity/cases/apps.mjs で Node 版と比べる。ここは、Linux で動かない OS の分と、失敗の扱い
#include "activity/samplers.hpp"

#include <stdexcept>

#include "activity/sampling_settings.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using activity::ForegroundApp;

namespace {

std::string described(const std::optional<ForegroundApp>& app) {
	return app ? app->process_name + "|" + app->window_title.value_or("(なし)") : "(無い)";
}

std::string from_osascript(const std::optional<std::string>& output) {
	return described(activity::foreground_from_osascript([&](const std::vector<std::string>& argv) {
		CHECK_STR(argv.at(0), "osascript");
		return output;
	}));
}

settings::Values values(std::map<std::string, std::string, std::less<>> pairs) {
	return settings::Values(std::move(pairs));
}

}

TEST(foreground_osascript, "前面のアプリ (macOS): 名前と窓の題名に分ける") {
	CHECK_STR(from_osascript("Safari|題名 | 続き\n"), "Safari|題名 ");
	CHECK_STR(from_osascript("Finder|\n"), "Finder|(なし)");
	CHECK_STR(from_osascript("Finder"), "Finder|(なし)");
	CHECK_STR(from_osascript("|題名"), "(無い)");
	CHECK_STR(from_osascript(std::nullopt), "(無い)");
}

TEST(sampling_plan_bounds, "控えを取る間隔: 切ってあれば無し、範囲の外と数でないものは直す") {
	const auto plan = activity::sampling_plan(values({ { "features.activity.app_sampling.enabled", "1" }, { "activity.app_sample_sec", "1e9" } }));
	CHECK_EQ(plan.app.value().count(), 600);
	CHECK(!plan.steam);
	const auto odd = activity::sampling_plan(values({ { "features.activity.steam.enabled", "1" }, { "activity.steam_interval_min", "Infinity" } }));
	CHECK(!odd.app);
	CHECK_EQ(odd.steam.value().count(), 5);
	CHECK_EQ(activity::sampling_plan(values({ { "features.activity.steam.enabled", "1" } })).steam.value().count(), 60);
}

TEST(app_sample_failures, "アプリの控え: 前面が読めなければ何も入れず、分類を頼めなくても控えは残る") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db::SharedDatabase database(std::move(db));
	std::optional<ForegroundApp> front;
	activity::Samplers samplers({
		.database = database, .read_foreground = [&] { return front; },
		.classify = [](const std::string&, const std::vector<std::string>& titles) {
			CHECK_EQ(titles.size(), std::size_t{ 1 });
			throw std::runtime_error("だめ");
		},
		.sample_steam = [] {}, .resolve_steam_names = [] {}, .log = portus::Logger{},
	});
	const auto rows = [&] { return database.with([](db::Database& d) { return testing_support::scalar_int(d, "SELECT COUNT(*) FROM app_samples"); }); };
	samplers.sample_app(30);
	CHECK_EQ(rows(), 0);
	front = ForegroundApp{ "Code", "窓" };
	samplers.sample_app(30);
	CHECK_EQ(rows(), 1);
}
