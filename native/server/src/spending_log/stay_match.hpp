// Domain: spending-log
#pragma once
//支出と、その頃の GPS の点を突き合わせる (server/spending-log/stay-match.ts)。推測では埋めず、どちらがどちらを裏付けたかを示す
#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::spending_log {

struct StayDays {
	portus::Json days;		//新しい日から。1 日の中は時刻の順
	std::size_t count = 0;
};

[[nodiscard]] StayDays match_stays(db::Database& db, const portus::Json& records);

}
