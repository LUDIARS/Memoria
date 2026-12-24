// Domain: code-volume
#include "code_volume/report.hpp"

#include <algorithm>
#include <map>
#include <utility>

#include <lapilli/js_math.hpp>

#include "code_volume/period.hpp"
#include "github/code_files.hpp"

namespace memoria::server::code_volume {

using portus::Json;

namespace {

constexpr std::size_t kTopRepos = 5;
constexpr double kDaysPerWeek = 7;

struct Lines {
	double additions = 0;
	double deletions = 0;

	[[nodiscard]] double changed() const { return additions + deletions; }
	void add(const Json& counted) {
		additions += counted.at("additions").as_number();
		deletions += counted.at("deletions").as_number();
	}
	void add(const Lines& other) {
		additions += other.additions;
		deletions += other.deletions;
	}
};

struct RepoLines {
	std::string repo;
	Lines all;
	Lines code;
};

double to_tenth(double value) {
	return lapilli::js_math::js_round(value * 10) / 10;
}

Lines code_lines(const Commit& commit) {
	Lines lines;
	for (const Json& file : commit.at("files").items()) {
		if (github::is_code_file(file.at("path").as_string())) lines.add(file);
	}
	return lines;
}

Json top_repos(std::vector<RepoLines> repos) {
	std::ranges::stable_sort(repos, [](const RepoLines& left, const RepoLines& right) {
		return std::pair(left.code.changed(), left.all.changed()) > std::pair(right.code.changed(), right.all.changed());
	});
	Json out = Json::array();
	for (std::size_t i = 0; i < std::min(repos.size(), kTopRepos); ++i) {
		out.push_back(Json::object({ { "repo", repos[i].repo }, { "changed", repos[i].all.changed() }, { "codeChanged", repos[i].code.changed() } }));
	}
	return out;
}

Json summarize_month(const std::string& month, const std::vector<Commit>& commits) {
	std::set<std::string> counted;
	std::vector<RepoLines> repos;
	std::map<std::string, std::size_t> positions;
	Lines all;
	Lines code;
	int truncated = 0;
	for (const Commit& commit : commits) {
		if (month_of(commit.at("authoredAt").as_string()) != month || !counted.insert(commit.at("sha").as_string()).second) continue;
		const std::string& name = commit.at("repo").as_string();
		const auto [found, added] = positions.try_emplace(name, repos.size());
		if (added) repos.push_back({ name, {}, {} });
		RepoLines& repo = repos[found->second];
		const Lines written = code_lines(commit);
		all.add(commit);
		repo.all.add(commit);
		code.add(written);
		repo.code.add(written);
		if (commit.at("filesTruncated").as_bool()) ++truncated;
	}
	const int days = days_in_month(month);
	const double weeks = days / kDaysPerWeek;
	return Json::object({
		{ "month", month }, { "days", days }, { "commits", counted.size() }, { "repos", repos.size() },
		{ "additions", all.additions }, { "deletions", all.deletions }, { "changed", all.changed() },
		{ "codeAdditions", code.additions }, { "codeDeletions", code.deletions }, { "codeChanged", code.changed() },
		{ "weeklyAvgChanged", to_tenth(all.changed() / weeks) }, { "weeklyAvgCodeChanged", to_tenth(code.changed() / weeks) },
		{ "topRepos", top_repos(repos) }, { "truncatedCommits", truncated },
	});
}

Json show_authors(const std::vector<Author>& authors) {
	Json out = Json::array();
	for (const Author& author : authors) out.push_back(Json::object({ { "kind", author.is_login ? "login" : "email" }, { "value", author.value } }));
	return out;
}

}

Json make_report(const std::vector<std::string>& written_months, const std::vector<Commit>& commits, const std::vector<Author>& authors, const std::string& generated_at) {
	const std::set<std::string> in_order(written_months.begin(), written_months.end());
	Json months = Json::array();
	double days = 0;
	double changed = 0;
	double code_changed = 0;
	for (const std::string& month : in_order) {
		Json one = summarize_month(month, commits);
		days += one.at("days").as_number();
		changed += one.at("changed").as_number();
		code_changed += one.at("codeChanged").as_number();
		months.push_back(std::move(one));
	}
	const double month_count = std::max(1.0, static_cast<double>(in_order.size()));
	const double weeks = (days > 0 ? days : kDaysPerWeek) / kDaysPerWeek;
	return Json::object({
		{ "generatedAt", generated_at }, { "authors", show_authors(authors) }, { "timeZone", "Asia/Tokyo" }, { "months", std::move(months) },
		{ "monthlyAvgChanged", to_tenth(changed / month_count) }, { "monthlyAvgCodeChanged", to_tenth(code_changed / month_count) },
		{ "weeklyAvgChanged", to_tenth(changed / weeks) }, { "weeklyAvgCodeChanged", to_tenth(code_changed / weeks) },
	});
}

}
