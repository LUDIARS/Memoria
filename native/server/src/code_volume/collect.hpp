// Domain: code-volume
#pragma once
//月と本人の名前ごとにコミットを探し、控えに無いものだけを取る
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "code_volume/commits.hpp"
#include "code_volume/github_commits.hpp"

namespace memoria::server::code_volume {

struct CollectRequest {
	std::vector<std::string> months;
	std::vector<Author> authors;
	std::function<bool(const std::string& repo)> is_excluded;
	std::function<void(const std::string& line)> report;		//進み具合
};

struct Collected {
	std::vector<Commit> commits;			//今回の検索に当たったもの (控えから出したものも含む)
	std::size_t fetched = 0;
	std::vector<std::string> overflow_days;		//1 日に絞っても 1,000 件を超え、読み切れなかった日
};

//cache はときどき保存しながら進める。失敗は std::exception
[[nodiscard]] Collected collect_commits(const GithubCommits& github, CommitCache& cache, const CollectRequest& request);

}
