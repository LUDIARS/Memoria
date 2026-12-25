// Domain: memo-and-diary
#pragma once
//日記 (/api/diary*) と週報 (/api/weekly*)
#include "diary/diary_jobs.hpp"
#include "http/route_table.hpp"

namespace memoria::server::diary {

//外部節の経路 (section_routes) も含む。weekly は、queue だけが週報のもの
[[nodiscard]] http::Routes routes(DiaryDeps diary, DiaryDeps weekly);

}
