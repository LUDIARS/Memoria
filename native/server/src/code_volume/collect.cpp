// Domain: code-volume
#include "code_volume/collect.hpp"

#include <map>
#include <utility>

namespace memoria::server::code_volume {

namespace {

constexpr std::size_t kSaveEvery = 50;
constexpr std::size_t kReportEvery = 25;

class Searcher {
public:
	Searcher(const GithubCommits& github, const CollectRequest& request, std::vector<std::string>& overflow_days) : github_(github), request_(request), overflow_days_(overflow_days) {}

	void search(const Author& author, const DateRange& range) {
		std::vector<CommitRef> hits;
		try {
			hits = github_.search(author, range);
		} catch (const TooManyCommits&) {
			if (range.from == range.to) {
				overflow_days_.push_back(author.value + ":" + range.from);
				return;
			}
			for (const DateRange& day : split_by_day(range)) search(author, day);
			return;
		}
		request_.report("search " + author.value + " " + range.from + ".." + range.to + ": " + std::to_string(hits.size()));
		for (CommitRef& hit : hits) add(std::move(hit));
	}

	[[nodiscard]] const std::vector<CommitRef>& found() const { return found_; }

private:
	//同じコミットが 2 度見つかれば、後のものを使う (順番は先のまま)
	void add(CommitRef hit) {
		if (request_.is_excluded(hit.repo)) return;
		const auto [known, added] = positions_.try_emplace(hit.sha, found_.size());
		if (added) found_.push_back(std::move(hit));
		else found_[known->second] = std::move(hit);
	}

	const GithubCommits& github_;
	const CollectRequest& request_;
	std::vector<std::string>& overflow_days_;
	std::vector<CommitRef> found_;
	std::map<std::string, std::size_t> positions_;
};

}

Collected collect_commits(const GithubCommits& github, CommitCache& cache, const CollectRequest& request) {
	Collected out;
	Searcher searcher(github, request, out.overflow_days);
	for (const std::string& month : request.months) {
		for (const Author& author : request.authors) {
			for (const DateRange& range : search_ranges(month)) searcher.search(author, range);
		}
	}
	std::vector<CommitRef> missing;
	for (const CommitRef& hit : searcher.found()) {
		if (!cache.find(hit.sha)) missing.push_back(hit);
	}
	for (const CommitRef& commit : missing) {
		cache.add(github.fetch(commit));
		++out.fetched;
		if (out.fetched % kReportEvery == 0 || out.fetched == missing.size()) request.report("detail " + std::to_string(out.fetched) + "/" + std::to_string(missing.size()));
		if (out.fetched % kSaveEvery == 0) cache.save();
	}
	cache.save();
	for (const CommitRef& hit : searcher.found()) out.commits.push_back(*cache.find(hit.sha));
	return out;
}

}
