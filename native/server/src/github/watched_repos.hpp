// Domain: github-access
#pragma once
//作業一覧 (repo_watch) に登録した GitHub のリポ。コミットを数える相手になる
#include <string>
#include <vector>

#include "db/schema/schema.hpp"

namespace memoria::server::github {

//"owner/name" の並び。一覧に出る順
[[nodiscard]] std::vector<std::string> watched_repos(db::Database& db);

}
