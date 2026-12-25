// Domain: concordia-integration
#include "repo_watch/github_summary.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::repo_watch {

using portus::Json;

namespace {

constexpr std::chrono::seconds kReplyTimeout{ 30 };
constexpr std::chrono::seconds kCommitsTimeout{ 9 };		//画面は 10 秒で諦めるので、それより先に答える
constexpr std::size_t kMaxShownBody = 200;

struct Answer {
	Json data;
	std::optional<std::string> error;
};

Answer ask(const github::ApiClient& client, const std::string& path, std::chrono::seconds timeout = kReplyTimeout) {
	try {
		const portus::FetchResponse response = github::get(client, path, std::chrono::steady_clock::now() + timeout);
		const std::string body = portus::utf8_decode_lossy(response.body);
		if (!response.ok()) return { {}, "GitHub API " + std::to_string(response.status) + ": " + js::slice_units(body, kMaxShownBody) };
		return { Json::parse(body), std::nullopt };
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	} catch (const std::exception& error) {
		return { {}, error.what() };
	}
}

//a ?? b
const Json& either(const Json& a, const Json& b) {
	return a.is_null() ? b : a;
}

std::string first_line(const Json& commit) {
	const std::string& message = commit.at("commit").at("message").as_string();
	return message.substr(0, message.find('\n'));
}

const Json& commit_time(const Json& commit) {
	return either(commit.at("commit").at("committer").at("date"), commit.at("commit").at("author").at("date"));
}

Json commit_url(const Json& commit, const std::string& slug) {
	const Json& url = commit.at("html_url");
	const Json& sha = commit.at("sha");
	if (!url.is_null() || !js::truthy(sha)) return url;
	return "https://github.com/" + slug + "/commit/" + js::to_string(sha);
}

Json item_of(const char* kind, const Json& found) {
	return Json::object({
		{ "kind", kind }, { "number", found.at("number") }, { "title", found.at("title") }, { "html_url", found.at("html_url") },
		{ "state", either(found.at("state"), "open") }, { "author", found.at("user").at("login") }, { "updated_at", found.at("updated_at") },
	});
}

bool can_show(const Json& found) {
	return found.at("number").is_number() && js::truthy(found.at("title")) && js::truthy(found.at("html_url"));
}

class SummaryBuilder {
public:
	SummaryBuilder(const github::ApiClient& client, const std::string& slug) : client_(client), slug_(slug) {}

	Summary build() {
		const Answer repo = ask(client_, "/repos/" + slug_);
		if (repo.error) {
			summary_.columns.set("fetch_error", *repo.error);
			return std::move(summary_);
		}
		summary_.is_found = true;
		const Json& branch = repo.data.at("default_branch");
		summary_.columns.set("default_branch", branch);
		const std::string branch_query = js::truthy(branch) ? portus::percent_encode_component(js::to_string(branch)) : "";
		if (!branch_query.empty()) add_last_commit(branch_query);
		add_pulls();
		add_issues(repo.data.at("open_issues_count"));
		sort_items();
		if (!branch_query.empty()) add_ci(branch_query);
		if (!errors_.empty()) summary_.columns.set("fetch_error", errors_);
		return std::move(summary_);
	}

private:
	void add_error(const char* what, const std::string& error) {
		if (!errors_.empty()) errors_ += " / ";
		errors_ += std::string(what) + ": " + error;
	}

	void add_last_commit(const std::string& branch_query) {
		const Answer commits = ask(client_, "/repos/" + slug_ + "/commits?sha=" + branch_query + "&per_page=1");
		if (commits.error) return add_error("commits", *commits.error);
		if (commits.data.items().empty()) return;
		const Json& last = commits.data.items().front();
		const std::string message = first_line(last);
		summary_.columns.set("last_commit_sha", last.at("sha"));
		summary_.columns.set("last_commit_message", message.empty() ? Json() : Json(message));
		summary_.columns.set("last_commit_url", commit_url(last, slug_));
		summary_.columns.set("last_commit_at", commit_time(last));
	}

	void add_pulls() {
		const Answer pulls = ask(client_, "/repos/" + slug_ + "/pulls?state=open&per_page=50&sort=updated&direction=desc");
		if (pulls.error) return add_error("pulls", *pulls.error);
		if (!pulls.data.is_array()) return;
		summary_.columns.set("open_pr_count", pulls.data.items().size());
		for (const Json& pull : pulls.data.items()) {
			if (can_show(pull)) summary_.items.push_back(item_of("pr", pull));
		}
	}

	//Issues API は PR も返すので除く。取れなければ、PR 込みの合計から引き算で出す
	void add_issues(const Json& open_total) {
		const Answer issues = ask(client_, "/repos/" + slug_ + "/issues?state=open&per_page=50&sort=updated&direction=desc");
		if (issues.error) {
			add_error("issues", *issues.error);
			const Json& pulls = summary_.columns.at("open_pr_count");
			if (!open_total.is_number()) return;
			summary_.columns.set("open_issue_count", pulls.is_null() ? open_total : Json(std::max(0.0, open_total.as_number() - pulls.as_number())));
			return;
		}
		if (!issues.data.is_array()) return;
		int count = 0;
		for (const Json& issue : issues.data.items()) {
			if (js::truthy(issue.at("pull_request")) || !can_show(issue)) continue;
			summary_.items.push_back(item_of("issue", issue));
			++count;
		}
		summary_.columns.set("open_issue_count", count);
	}

	void sort_items() {
		std::vector<Json> items = summary_.items.items();
		std::ranges::stable_sort(items, [](const Json& a, const Json& b) {
			const std::string& time_a = a.at("updated_at").as_string();
			const std::string& time_b = b.at("updated_at").as_string();
			return time_a == time_b ? a.at("kind").as_string() < b.at("kind").as_string() : time_a > time_b;
		});
		summary_.items = Json(std::move(items));
	}

	void add_ci(const std::string& branch_query) {
		const Answer runs = ask(client_, "/repos/" + slug_ + "/actions/runs?branch=" + branch_query + "&per_page=1");
		if (runs.error) return add_error("ci", *runs.error);
		const Json::Array& list = runs.data.at("workflow_runs").items();
		if (list.empty()) return;
		const Json& run = list.front();
		summary_.columns.set("ci_status", run.at("status"));
		summary_.columns.set("ci_conclusion", run.at("conclusion"));
		summary_.columns.set("ci_url", run.at("html_url"));
		summary_.columns.set("ci_workflow_name", run.at("name"));
		summary_.columns.set("ci_run_at", run.at("updated_at"));
	}

	const github::ApiClient& client_;
	const std::string& slug_;
	Summary summary_;
	std::string errors_;
};

}

Summary fetch_summary(const github::ApiClient& client, const std::string& slug) {
	return SummaryBuilder(client, slug).build();
}

Json fetch_recent_commits(const github::ApiClient& client, const std::string& slug, const std::string& branch, double limit) {
	const std::string branch_query = branch.empty() ? "" : "sha=" + portus::percent_encode_component(branch) + "&";
	Answer answer = ask(client, "/repos/" + slug + "/commits?" + branch_query + "per_page=" + js::to_string(limit), kCommitsTimeout);
	if (!answer.error && !answer.data.is_array()) answer.error = "GitHub: the list of commits is not an array";
	Json items = Json::array();
	for (const Json& commit : answer.data.items()) {
		const Json& sha = commit.at("sha");
		const Json url = commit_url(commit, slug);
		if (!js::truthy(sha) || !js::truthy(url)) continue;
		items.push_back(Json::object({
			{ "sha", sha }, { "message", first_line(commit) }, { "html_url", url },
			{ "author", either(commit.at("author").at("login"), commit.at("commit").at("author").at("name")) }, { "when", commit_time(commit) },
		}));
	}
	return Json::object({ { "items", std::move(items) }, { "error", answer.error ? Json(*answer.error) : Json() } });
}

}
