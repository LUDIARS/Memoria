// Domain: code-volume
#pragma once
//GitHub に、本人のコミットと 1 つごとの変更行数を聞く
#include <chrono>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/net.hpp>

#include "code_volume/commits.hpp"
#include "code_volume/period.hpp"
#include "github/api_client.hpp"

namespace memoria::server::code_volume {

//範囲の中が 1,000 件を超えていて、全部は読めない
class TooManyCommits : public std::runtime_error {
public:
	explicit TooManyCommits(double total);
};

class GithubCommits {
public:
	using Sleep = std::function<void(std::chrono::milliseconds)>;
	//上限に当たったら、明けるまで sleep で待ってやり直す
	GithubCommits(github::ApiClient client, Sleep sleep) : client_(std::move(client)), sleep_(std::move(sleep)) {}

	//その範囲の、マージを除くコミット。失敗は std::exception
	[[nodiscard]] std::vector<CommitRef> search(const Author& author, const DateRange& range) const;
	[[nodiscard]] Commit fetch(const CommitRef& commit) const;
	//見えないリポも、非公開として扱う
	[[nodiscard]] bool is_private(const std::string& repo) const;

private:
	[[nodiscard]] portus::Json ask(const std::string& path) const;

	const github::ApiClient client_;
	const Sleep sleep_;
};

}
