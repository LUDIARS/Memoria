// Domain: task-management
#pragma once
//Concordia・Genius・Chrome 拡張・MCP が使うタスクの口。Actio へ取り次ぐだけで、手元には置かない
#include "http/route_table.hpp"
#include "tasks/journal.hpp"

namespace memoria::server::tasks {

//GET・POST /api/tasks、PATCH・DELETE /api/tasks/{id}、/api/tasks/categories、POST /api/tasks/{id}/share/actio。
//Actio の設定が無い・届かないときは 500 (理由はログにだけ残す)
[[nodiscard]] http::Routes routes(JournalDeps deps);

}
