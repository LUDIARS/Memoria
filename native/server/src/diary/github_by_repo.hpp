// Domain: memo-and-diary
#pragma once
//コミットを、リポごとの数とはじめの 3 件にまとめる
#include <vector>

#include <portus/json.hpp>

#include "github/user_commits.hpp"

namespace memoria::server::diary {

//{ repos: [{ repo, count, samples: [{ sha, message }] }], total }。多い順
[[nodiscard]] portus::Json github_by_repo(const std::vector<github::Commit>& commits);

//github::day_commits の返す形から
[[nodiscard]] portus::Json github_by_repo(const portus::Json& day);

}
