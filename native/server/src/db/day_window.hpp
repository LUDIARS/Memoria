// Domain: persistence
#pragma once
//「直近 n 日」を SQLite の datetime('now', ?) に渡す形
#include <string>

namespace memoria::server::db {

//`-${days} days`。負の数は SQLite が読めない形になり、どの行にも当たらない (Node 版と同じ)
[[nodiscard]] std::string days_ago(double days);

}
