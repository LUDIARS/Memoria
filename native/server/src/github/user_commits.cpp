// Domain: github-access
#include "github/user_commits.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

#include <portus/json.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "github/api_client.hpp"
#include "js/text.hpp"

namespace memoria::server::github {

using portus::Json;

namespace {

constexpr std::chrono::milliseconds kTotalTimeout{ 60'000 };	//全部のリポを合わせて
constexpr std::size_t kShaUnits = 7;
constexpr std::size_t kMessageUnits = 200;
constexpr std::size_t kSamplesPerRepo = 3;

using Clock = std::chrono::steady_clock;

//a || b
const std::string& either(const std::string& a, const std::string& b) {
	return a.empty() ? b : a;
}

}

Commit read_commit(const std::string& repo, const Json& item) {
	const Json& commit = item.at("commit");
	const std::string& message = commit.at("message").as_string();
	return {
		.repo = repo,
		.sha = js::slice_units(item.at("sha").as_string(), kShaUnits),
		.message = js::slice_units(message.substr(0, message.find('\n')), kMessageUnits),
		.author = either(commit.at("author").at("name").as_string(), item.at("author").at("login").as_string()),
		.created_at = either(commit.at("author").at("date").as_string(), commit.at("committer").at("date").as_string()),
		.url = item.at("html_url").as_string(),
	};
}

std::optional<std::vector<Commit>> repo_commits(const CommitQuery& query, const std::string& repo, Clock::time_point deadline) {
	const ApiClient client = { .base = query.api_base, .token = query.token, .user_agent = "Memoria-diary/0.1", .stop = query.stop };
	const std::string conditions = "/commits?author=" + portus::percent_encode_component(query.user) + "&since=" + portus::percent_encode_component(query.since)
		+ "&until=" + portus::percent_encode_component(query.until) + "&per_page=100";
	const portus::FetchResponse response = get(client, "/repos/" + repo + conditions, deadline);
	if (!response.ok()) return std::nullopt;
	const Json items = Json::parse(portus::utf8_decode_lossy(response.body));
	if (!items.is_array()) throw std::runtime_error("GitHub: the list of commits is not an array");
	std::vector<Commit> commits;
	for (const Json& item : items.items()) commits.push_back(read_commit(repo, item));
	return commits;
}

std::vector<Commit> user_commits(const CommitQuery& query) {
	const Clock::time_point deadline = Clock::now() + kTotalTimeout;
	std::vector<Commit> commits;
	for (const std::string& repo : query.repos) {
		std::optional<std::vector<Commit>> found = repo_commits(query, repo, deadline);
		if (found) commits.insert(commits.end(), std::make_move_iterator(found->begin()), std::make_move_iterator(found->end()));
	}
	return commits;
}

std::vector<RepoCommits> by_repo(const std::vector<Commit>& commits) {
	std::vector<RepoCommits> repos;
	std::unordered_map<std::string, std::size_t> positions;
	for (const Commit& commit : commits) {
		const auto [found, added] = positions.try_emplace(commit.repo, repos.size());
		if (added) repos.push_back({ .repo = commit.repo, .count = 0, .samples = {} });
		RepoCommits& repo = repos[found->second];
		repo.count += 1;
		if (repo.samples.size() < kSamplesPerRepo) repo.samples.push_back(commit);
	}
	std::ranges::stable_sort(repos, std::greater<>(), &RepoCommits::count);
	return repos;
}

}
