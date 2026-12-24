// Domain: environment-sensing
#pragma once
//ある場所の予報を全部の相手に聞き、突き合わせた結果を残す (weather_ensemble_snapshots)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "geo/distance.hpp"
#include "weather/deps.hpp"
#include "weather/ensemble.hpp"

namespace memoria::server::weather {

struct EnsembleRun {
	std::int64_t snapshot_id = 0;
	std::string date;		//聞いた日 (この PC の時間帯)
	double agreement_threshold = 0;
	portus::Json sources;	//[{ id, ok, error, points }]
	int answered = 0;
	int failed = 0;
	std::vector<EnsembleHour> hours;		//今日と明日の全部
};

[[nodiscard]] EnsembleRun run_ensemble(const WeatherDeps& deps, const geo::Point& at, const std::optional<std::string>& label, std::int64_t now_ms);

//新しい順
[[nodiscard]] portus::Json list_ensembles(db::Database& db, double limit);
//無ければ null
[[nodiscard]] portus::Json find_ensemble(db::Database& db, double id);

}
