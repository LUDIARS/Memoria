// Domain: web-frontend
#pragma once
//乗車の記録の一覧と、手で足すフォーム
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::transit_screen {

inline constexpr const char* kRides = "/ui/transit/rides";

struct RidePlace {
	std::string date;		//この日だけ。空なら新しい順
	bool is_adding = false;

	[[nodiscard]] std::string address() const;
};

[[nodiscard]] Html ride_list(const portus::Json& rides, const RidePlace& place);
[[nodiscard]] Html ride_form(const RidePlace& place);

}
