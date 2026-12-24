// Domain: web-frontend
#pragma once
//位置の記録の点を、歩き・乗り物・停止に分けた時間
#include <portus/json.hpp>

namespace memoria::server::ui::diary_screen {

struct Movement {
	double walking_minutes = 0;
	double riding_minutes = 0;
	double still_minutes = 0;
};

//points は /api/locations の points (時刻の順)
[[nodiscard]] Movement movement_of(const portus::Json& points);

}
