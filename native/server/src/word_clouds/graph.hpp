// Domain: word-clouds
#pragma once
//クラウドどうしの親子を、いま見ているものから近い順に集めた図
#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::word_clouds {

//{ current, radius, nodes, edges }。radius は何段先まで集めるか。id の行は必ずあること
[[nodiscard]] portus::Json graph_around(db::Database& db, double id, double radius);

}
