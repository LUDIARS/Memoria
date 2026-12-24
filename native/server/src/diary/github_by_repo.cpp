// Domain: memo-and-diary
#include "diary/github_by_repo.hpp"

#include <utility>

namespace memoria::server::diary {

using portus::Json;

Json github_by_repo(const std::vector<github::Commit>& commits) {
	Json repos = Json::array();
	for (const github::RepoCommits& repo : github::by_repo(commits)) {
		Json samples = Json::array();
		for (const github::Commit& commit : repo.samples) samples.push_back(Json::object({ { "sha", commit.sha }, { "message", commit.message } }));
		repos.push_back(Json::object({ { "repo", repo.repo.empty() ? "(unknown)" : repo.repo }, { "count", repo.count }, { "samples", std::move(samples) } }));
	}
	return Json::object({ { "repos", std::move(repos) }, { "total", commits.size() } });
}

Json github_by_repo(const Json& day) {
	std::vector<github::Commit> commits;
	for (const Json& commit : day.at("commits").items()) {
		github::Commit one;
		one.repo = commit.at("repo").as_string();
		one.sha = commit.at("sha").as_string();
		one.message = commit.at("message").as_string();
		commits.push_back(std::move(one));
	}
	return github_by_repo(commits);
}

}
