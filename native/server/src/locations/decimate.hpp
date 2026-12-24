// Domain: location-and-presence
#pragma once
//近すぎる点を間引く (/api/locations/recent)
#include <portus/json.hpp>

namespace memoria::server::locations {

//最後に残した点から min_distance_m 以上離れた点だけを残し、limit 個で止める。points は lat と lon を持つ行の並び
[[nodiscard]] portus::Json decimate(const portus::Json& points, double min_distance_m, double limit);

}
