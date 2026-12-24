// Domain: github-access
#include "github/day_commits.hpp"

#include <chrono>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <utility>

#include <portus/http_message.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "github/api_client.hpp"
#include "github/user_commits.hpp"
#include "js/text.hpp"

namespace memoria::server::github {

using portus::Json;

namespace {

constexpr std::chrono::milliseconds kTotalTimeout{ 60'000 };	//全部のリポを合わせて
constexpr std::size_t kErrorUnits = 300;

using Clock = std::chrono::steady_clock;

Json parse_body(const portus::FetchResponse& response) {
	return Json::parse(portus::utf8_decode_lossy(response.body));
}

Json commit_view(const std::string& repo, const Json& item) {
	const Commit commit = read_commit(repo, item);
	return Json::object({
		{ "repo", commit.repo }, { "sha", commit.sha }, { "message", commit.message }, { "author", commit.author }, { "created_at", commit.created_at }, { "url", commit.url },
	});
}

struct Found {
	Json commits = Json::array();
	Json errors = Json::array();
};

Found commits_of_repos(const ApiClient& client, const DayQuery& query, Clock::time_point deadline) {
	Found found;
	const std::string conditions = "/commits?author=" + portus::percent_encode_component(query.user) + "&since=" + portus::percent_encode_component(query.date + "T00:00:00Z")
		+ "&until=" + portus::percent_encode_component(query.date + "T23:59:59Z") + "&per_page=100";
	for (const std::string& repo : query.repos) {
		const portus::FetchResponse response = get(client, "/repos/" + repo + conditions, deadline);
		if (!response.ok()) {
			found.errors.push_back(repo + ": " + std::to_string(response.status) + " " + portus::status_text(response.status));
			continue;
		}
		const Json items = parse_body(response);
		if (!items.is_array()) throw std::runtime_error("GitHub: the list of commits is not an array");
		for (const Json& item : items.items()) found.commits.push_back(commit_view(repo, item));
	}
	return found;
}

Found search_commits(const ApiClient& client, const DayQuery& query, Clock::time_point deadline) {
	const std::string words = "author:" + query.user + " author-date:" + query.date;
	const portus::FetchResponse response = get(client, "/search/commits?q=" + portus::percent_encode_component(words) + "&per_page=100", deadline);
	if (!response.ok()) {
		throw std::runtime_error("github API " + std::to_string(response.status) + ": " + js::slice_units(portus::utf8_decode_lossy(response.body), kErrorUnits));
	}
	Found found;
	const Json reply = parse_body(response);
	for (const Json& item : reply.at("items").items()) found.commits.push_back(commit_view(item.at("repository").at("full_name").as_string(), item));
	return found;
}

}

Json day_commits(const DayQuery& query) {
	const ApiClient client = { .base = query.api_base, .token = query.token, .user_agent = "Memoria-diary/0.1", .stop = query.stop };
	const Clock::time_point deadline = Clock::now() + kTotalTimeout;
	try {
		Found found = query.repos.empty() ? search_commits(client, query, deadline) : commits_of_repos(client, query, deadline);
		Json out = Json::object({ { "commits", std::move(found.commits) } });
		if (!found.errors.items().empty()) out.set("errors", std::move(found.errors));
		out.set("fetched_at", portus::iso_time(portus::now_ms()));
		return out;
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	} catch (const std::exception& error) {
		return Json::object({ { "error", error.what() } });
	}
}

}
