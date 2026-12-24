// Domain: environment-sensing
#pragma once
//取ってあった予報 (weather_snapshots) と、予報を聞く場所
#include <cstdint>
#include <optional>
#include <string>

#include "db/schema/schema.hpp"
#include "settings/store.hpp"
#include "weather/forecast.hpp"

namespace memoria::server::weather {

struct Snapshot {
	std::string date;
	double fetched_at = 0;
	Forecast forecast;
};

//聞くたびに 1 行足す。日記は、その日のいちばん新しい行を読む
void insert_snapshot(db::Database& db, const std::string& date, const Forecast& forecast);
[[nodiscard]] std::optional<Snapshot> latest_snapshot(db::Database& db);
[[nodiscard]] std::optional<Snapshot> latest_snapshot_of(db::Database& db, const std::string& date);

//設定で決めた場所。(0, 0) は決めていないものとして扱う
[[nodiscard]] std::optional<geo::Point> fixed_location(const settings::Values& values);
//いちばん新しい位置の記録
[[nodiscard]] std::optional<geo::Point> latest_gps(db::Database& db);

}
