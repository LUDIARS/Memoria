// Domain: location-and-presence
#pragma once
//作業場所の一覧 (work_locations)
#include <cstdint>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::workplaces {

inline constexpr double kDefaultLimit = 200;
inline constexpr double kMaxPlaces = 500;		//いまいる場所を探すときに見る数

//新しく作った順
[[nodiscard]] portus::Json list(db::Database& db, double limit = kMaxPlaces, double offset = 0);
//無ければ null
[[nodiscard]] portus::Json find(db::Database& db, double id);

//body は画面から来たまま。name は確かめて整えたもの
std::int64_t insert(db::Database& db, const std::string& name, const portus::Json& body);
//body にある項目のうち、受け付ける型のものだけを書く
void update(db::Database& db, double id, const portus::Json& body);
void remove(db::Database& db, double id);

}
