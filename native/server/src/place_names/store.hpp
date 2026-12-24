// Domain: location-and-presence
#pragma once
//gps_locations の、場所の名前の列 (server/db.ts)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "db/schema/schema.hpp"
#include "geo/distance.hpp"

namespace memoria::server::place_names {

struct Resolution {
	std::optional<std::string> name;
	std::optional<std::string> address;
	std::string source = "failed";		//"places" / "geocode" / "cached" / "failed"
};

struct Fix {
	std::int64_t id = 0;
	geo::Point at;
};

enum class Progress {
	missing,		//消えた点
	open,
	resolved,		//調べた (失敗も含む)
};

[[nodiscard]] Progress progress_of(db::Database& db, std::int64_t id);
//まだ調べていない点。新しい順
[[nodiscard]] std::vector<Fix> unresolved(db::Database& db, double limit);
//10m ほどの範囲で、もう分かっている名前
[[nodiscard]] std::optional<Resolution> known_nearby(db::Database& db, const geo::Point& at);
void save(db::Database& db, std::int64_t id, const Resolution& resolution);

}
