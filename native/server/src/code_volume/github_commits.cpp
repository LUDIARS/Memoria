// Domain: code-volume
#include "code_volume/github_commits.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

#include <lapilli/url.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"

namespace memoria::server::code_volume {

using portus::Json;

namespace {

constexpr double kMaxSearchHits = 1'000;
constexpr std::size_t kHitsPerPage = 100;
constexpr std::size_t kFilesPerPage = 300;
constexpr int kMaxFilePages = 10;
constexpr int kMaxRetries = 4;
constexpr std::chrono::seconds kTimeout{ 60 };
constexpr std::int64_t kDefaultWaitMs = 60'000;
constexpr double kMsPerSecond = 1'000;

//Number(headers.get(name))。無ければ 0
double number_header(const portus::Headers& headers, const char* name) {
	return portus::js_number(headers.combined(name).value_or("")).value_or(0);
}

bool is_rate_limited(const portus::FetchResponse& response) {
	const std::optional<std::string> remaining = response.headers.combined("x-ratelimit-remaining");
	return response.status == 429 || (response.status == 403 && (remaining == "0" || response.headers.combined("retry-after")));
}

std::chrono::milliseconds wait_time(const portus::Headers& headers) {
	const double retry_after = number_header(headers, "retry-after");
	const double reset = number_header(headers, "x-ratelimit-reset");
	double wait = static_cast<double>(kDefaultWaitMs);
	if (retry_after > 0) wait = retry_after * kMsPerSecond;
	else if (reset > 0) wait = std::max(kMsPerSecond, reset * kMsPerSecond - static_cast<double>(portus::now_ms()) + kMsPerSecond);
	return std::chrono::milliseconds(static_cast<std::int64_t>(wait));
}

Json number_or_zero(const Json& value) {
	return value.is_null() ? Json(0) : value;
}

}

TooManyCommits::TooManyCommits(double total) : std::runtime_error("search returned " + Json(total).dump() + " results (> " + Json(kMaxSearchHits).dump() + ")") {}

Json GithubCommits::ask(const std::string& path) const {
	for (int attempt = 0;; ++attempt) {
		const portus::FetchResponse response = github::get(client_, path, std::chrono::steady_clock::now() + kTimeout);
		if (response.status == 200) return Json::parse(portus::utf8_decode_lossy(response.body));
		if (!is_rate_limited(response) || attempt >= kMaxRetries) throw std::runtime_error("GitHub " + std::to_string(response.status) + ": " + client_.base + path);
		sleep_(wait_time(response.headers));
	}
}

std::vector<CommitRef> GithubCommits::search(const Author& author, const DateRange& range) const {
	const std::string words = lapilli::url::encode_uri_component((author.is_login ? "author:" : "author-email:") + author.value + " author-date:" + range.from + ".." + range.to + " merge:false");
	std::vector<CommitRef> found;
	for (int page = 1;; ++page) {
		const Json body = ask("/search/commits?q=" + words + "&per_page=" + std::to_string(kHitsPerPage) + "&page=" + std::to_string(page) + "&sort=author-date&order=asc");
		const double total = body.at("total_count").as_number();
		if (total > kMaxSearchHits) throw TooManyCommits(total);
		const Json::Array& items = body.at("items").items();
		for (const Json& item : items) {
			const std::string& sha = item.at("sha").as_string();
			const std::string& repo = item.at("repository").at("full_name").as_string();
			if (!sha.empty() && !repo.empty()) found.push_back({ sha, repo });
		}
		if (items.size() < kHitsPerPage || static_cast<double>(found.size()) >= total) return found;
	}
}

Commit GithubCommits::fetch(const CommitRef& commit) const {
	std::string authored_at;
	Json additions = 0;
	Json deletions = 0;
	Json changes = Json::array();
	bool is_truncated = false;
	for (int page = 1; page <= kMaxFilePages; ++page) {
		const Json body = ask("/repos/" + commit.repo + "/commits/" + commit.sha + "?per_page=" + std::to_string(kFilesPerPage) + "&page=" + std::to_string(page));
		if (page == 1) {
			authored_at = body.at("commit").at("author").at("date").as_string();
			additions = number_or_zero(body.at("stats").at("additions"));
			deletions = number_or_zero(body.at("stats").at("deletions"));
		}
		const Json::Array& files = body.at("files").items();
		for (const Json& file : files) {
			if (!js::truthy(file.at("filename"))) continue;
			changes.push_back(Json::object({ { "path", file.at("filename") }, { "additions", number_or_zero(file.at("additions")) }, { "deletions", number_or_zero(file.at("deletions")) } }));
		}
		if (files.size() < kFilesPerPage) break;
		is_truncated = page == kMaxFilePages;
	}
	if (authored_at.empty()) throw std::runtime_error("commit without author date: " + commit.repo + "@" + commit.sha);
	return Json::object({
		{ "sha", commit.sha }, { "repo", commit.repo }, { "authoredAt", authored_at }, { "additions", std::move(additions) }, { "deletions", std::move(deletions) },
		{ "files", std::move(changes) }, { "filesTruncated", is_truncated },
	});
}

bool GithubCommits::is_private(const std::string& repo) const {
	try {
		return ask("/repos/" + repo).at("private") != Json(false);
	} catch (const std::exception&) {
		return true;
	}
}

}
