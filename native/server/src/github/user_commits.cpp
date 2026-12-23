#include "github/user_commits.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

#include <portus/json.hpp>
#include <portus/net.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/text.hpp"
#include "net/web_url.hpp"

namespace memoria::server::github {

using portus::Json;

namespace {

constexpr const char* kPublicApi = "https://api.github.com";
constexpr std::chrono::milliseconds kTotalTimeout{ 60'000 };	//全部のリポを合わせて
constexpr int kMaxRedirects = 5;
constexpr std::size_t kShaUnits = 7;
constexpr std::size_t kMessageUnits = 200;
constexpr std::size_t kSamplesPerRepo = 3;

using Clock = std::chrono::steady_clock;

int remaining_ms(Clock::time_point deadline) {
	const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
	if (left.count() <= 0) throw std::runtime_error("GitHub: timed out");
	return static_cast<int>(left.count());
}

//名前の変わったリポは 301 で新しい場所を教えてくる。鍵を付けて送るので、同じ相手の中だけで従う
portus::FetchResponse get(const CommitQuery& query, std::string url, Clock::time_point deadline) {
	std::optional<net::WebUrl> target = net::parse_web_url(url);
	if (!target || !net::is_http(*target)) throw std::runtime_error("GitHub: cannot read the address of the repository");
	const std::string origin = target->origin();
	for (int hops = 0;; ++hops) {
		portus::FetchRequest request;
		request.headers = { { "Accept", "application/vnd.github+json" }, { "X-GitHub-Api-Version", "2022-11-28" }, { "User-Agent", "Memoria-diary/0.1" } };
		if (!query.token.empty()) request.headers.emplace_back("Authorization", "Bearer " + query.token);
		request.timeout_ms = remaining_ms(deadline);
		request.return_redirects = true;
		request.cancel = query.stop;
		portus::FetchResponse response = portus::fetch(target->href(), request);
		const std::optional<std::string> location = response.headers.combined("location");
		if (response.status < 300 || response.status >= 400 || !location || hops == kMaxRedirects) return response;
		std::optional<net::WebUrl> next = net::resolve_web_url(*location, *target);
		if (!next || next->origin() != origin) return response;
		target = std::move(next);
	}
}

//a || b
const std::string& either(const std::string& a, const std::string& b) {
	return a.empty() ? b : a;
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

}

std::string api_base(const EnvLookup& env) {
	std::string base = env("MEMORIA_GITHUB_API_BASE").value_or("");
	while (!base.empty() && base.back() == '/') base.pop_back();
	return base.empty() ? kPublicApi : base;
}

std::vector<Commit> user_commits(const CommitQuery& query) {
	const Clock::time_point deadline = Clock::now() + kTotalTimeout;
	const std::string conditions = "/commits?author=" + portus::percent_encode_component(query.user) + "&since=" + portus::percent_encode_component(query.since)
		+ "&until=" + portus::percent_encode_component(query.until) + "&per_page=100";
	std::vector<Commit> commits;
	for (const std::string& repo : query.repos) {
		const portus::FetchResponse response = get(query, query.api_base + "/repos/" + repo + conditions, deadline);
		if (!response.ok()) continue;
		const Json items = Json::parse(portus::utf8_decode_lossy(response.body));
		if (!items.is_array()) throw std::runtime_error("GitHub: the list of commits is not an array");
		for (const Json& item : items.items()) commits.push_back(read_commit(repo, item));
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
