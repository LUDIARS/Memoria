// Domain: daily-briefing
#pragma once
//ブリーフィングの設定 (server/briefing/config.ts)
#include <optional>
#include <string>
#include <vector>

#include "geo/distance.hpp"
#include "settings/store.hpp"

namespace memoria::server::briefing {

struct Settings {
	bool is_enabled = true;
	double interval_minutes = 30;
	double first_hour = 6;			//この時から
	double end_hour = 23;			//この時の手前まで送る
	bool sends_to_discord = true;
	bool sends_to_hora = false;		//Hora (机の上のキャラクター) に話させる
	std::string hora_url;
	bool has_trains = true;
	bool has_weather = true;
	bool has_environment = true;
	bool has_news = true;
	bool has_tasks = true;
	bool has_disasters = true;
	std::vector<std::string> train_lines;		//路線名の一部。空なら「未設定」と出す
	double news_minutes = 30;
	std::string warning_area;					//気象庁の地域の番号 ("130000" など)。空なら警報は出さない
	double min_quake_scale = 30;				//これより小さい揺れは出さない (30 = 震度 3)
	std::optional<geo::Point> fixed_location;	//無ければ、いちばん新しい位置を使う

	[[nodiscard]] bool has_any_section() const { return has_trains || has_weather || has_environment || has_news || has_tasks || has_disasters; }
};

[[nodiscard]] Settings briefing_settings(const settings::Values& values);

}
