// Domain: dev-throughput
#pragma once
//開発量の数え方。Revisor に入った PR と、GitHub のコミット・コードの追加行
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "config.hpp"
#include "github/api_client.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::dev_throughput {

struct MergedPullRequest {
	std::string repository;
	std::string updated_at;		//一覧はマージの時刻を持たないので、最後の更新をマージの日とする
};

struct MergeCount {
	int total = 0;
	portus::Json by_repo = portus::Json::object();		//{ "owner/name": 件数 }
};

//REVISOR_URL の Revisor に、マージの済んだ PR の一覧を聞く。失敗は std::exception
[[nodiscard]] std::vector<MergedPullRequest> fetch_merged_pull_requests(const EnvLookup& env, const runtime::StopFlag& stop);

//days のどの日にも項目を作る。ほかの日のものは数えない
[[nodiscard]] std::map<std::string, MergeCount> count_merges(const std::vector<MergedPullRequest>& pull_requests, const std::vector<std::string>& days);

//GitHub の検索は 1 分に 30 回まで。超えたら、その回はもう聞かない
class GithubRateLimitError : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

struct GithubSearch {
	github::ApiClient client;
	std::string org;
};

//その日に、org の既定の枝へ載ったコミットの数
[[nodiscard]] double count_commits(const GithubSearch& search, const std::string& day);

//1 度数えたコミットの行数を覚えておく所
struct AdditionsCache {
	std::function<std::optional<double>(const std::string& repo, const std::string& sha)> read;
	std::function<void(const std::string& repo, const std::string& sha, double additions)> save;
};

//同じ日のコミット (マージを除く) が足したコードの行数。1 つでも読み切れなければ std::exception。pause は検索の間に置く間
[[nodiscard]] double count_code_additions(const GithubSearch& search, const std::string& day, const AdditionsCache& cache, const std::function<void()>& pause);

}
