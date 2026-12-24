// Domain: environment-sensing
#pragma once
//食べた場所を決める: 手で入れたもの → 写真に書かれた位置 → その時刻の前後 5 分の位置の記録
#include <optional>
#include <string>
#include <string_view>

#include "db/schema/schema.hpp"

namespace memoria::server::meals {

struct Point {
	double lat = 0;
	double lon = 0;
};

struct Location {
	std::optional<double> lat;
	std::optional<double> lon;
	const char* source = "none";
	std::optional<std::string> label;
};

inline constexpr const char* kManualSource = "manual";
inline constexpr const char* kManualLabel = "手動指定";

[[nodiscard]] Location locate(db::Database& db, const std::optional<Point>& manual, const std::optional<Point>& photo, std::int64_t eaten_at_ms);

}
