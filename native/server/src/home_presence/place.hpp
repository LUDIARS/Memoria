// Domain: home-presence-notice
#pragma once
//自宅の場所と、いちばん新しい位置 (server/home-presence/home.ts・latest-fix.ts)
#include <cstdint>
#include <optional>
#include <string>

#include "db/schema/schema.hpp"
#include "geo/distance.hpp"
#include "settings/store.hpp"

namespace memoria::server::home_presence {

struct Home {
	geo::Point at;
	double radius_m = 0;
	const char* source;		//"work_location" (作業場所の自宅)・"weather" (天気の固定の場所)
	std::string name;
};
//作業場所の自宅 → 天気の固定の場所、の順
[[nodiscard]] std::optional<Home> find_home(db::Database& db, const settings::Values& values);

struct Fix {
	geo::Point at;
	std::int64_t recorded_at = 0;
};
//精度の悪い点 (周りの WiFi から見積もったものなど) は使わない
[[nodiscard]] std::optional<Fix> latest_fix(db::Database& db);

}
