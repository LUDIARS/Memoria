// Domain: location-and-presence
#pragma once
//端末から届いた位置 1 つ
#include <cstdint>
#include <optional>
#include <string>

#include "geo/distance.hpp"

namespace memoria::server::locations {

struct Fix {
	std::string user_id = "me";
	std::optional<std::string> device_id;
	std::string recorded_at;		//ふつうは UTC の ISO の形。端末が送った文字列はそのまま
	geo::Point at;
	std::optional<double> accuracy_m;
	std::optional<double> altitude_m;
	std::optional<double> velocity_kmh;
	std::optional<double> course_deg;
	std::optional<double> battery_pct;
	std::optional<std::string> conn;
	std::optional<std::string> raw_json;
};

enum class Outcome {
	inserted,
	merged,			//止まったままなので、直前の行を新しい点で置き換えた
	duplicate,		//同じ端末・同じ時刻の行がもうある。何も書いていない
};

struct Stored {
	Outcome outcome = Outcome::inserted;
	std::int64_t id = 0;
};

}
