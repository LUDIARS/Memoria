// Domain: code-volume
#include "code_volume/command.hpp"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <thread>

#include <lapilli/fs.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "code_volume/collect.hpp"
#include "code_volume/period.hpp"
#include "code_volume/report.hpp"
#include "github/cli_token.hpp"
#include "js/pretty_json.hpp"
#include "js/regexp.hpp"

namespace memoria::server::code_volume {

using portus::Json;

namespace {

constexpr const char* kDefaultCache = "../data/code-volume/commits.json";		//server/ から見た場所
constexpr const char* kUsage = "usage: memoria-server code-volume --months 2025-09,2026-09 --author <login> [--author-email <email>]...\n"
	"  [--out <report.html>] [--json <report.json>] [--cache <commits.json>] [--exclude-repo <regex>]";

struct Options {
	std::vector<std::string> months;
	std::vector<Author> authors;
	std::optional<std::string> html_path;
	std::optional<std::string> json_path;
	std::string cache_path = kDefaultCache;
	std::optional<js::RegExp> excluded;
};

[[noreturn]] void refuse(const std::string& reason) {
	throw std::invalid_argument(reason + "\n" + kUsage);
}

std::vector<std::string> read_months(std::string_view text) {
	std::vector<std::string> months;
	for (std::size_t start = 0; start <= text.size();) {
		const std::size_t end = std::min(text.find(',', start), text.size());
		const std::string month(portus::ecma_trim(text.substr(start, end - start)));
		start = end + 1;
		if (month.empty()) continue;
		check_month(month);
		months.push_back(month);
	}
	return months;
}

Options read_options(const std::vector<std::string>& args) {
	Options options;
	for (std::size_t i = 0; i < args.size(); i += 2) {
		const std::string& key = args[i];
		if (i + 1 == args.size() || args[i + 1].starts_with("--")) refuse(key + " needs a value");
		const std::string& value = args[i + 1];
		if (key == "--months") {
			for (std::string& month : read_months(value)) options.months.push_back(std::move(month));
		} else if (key == "--author") options.authors.push_back({ true, value });
		else if (key == "--author-email") options.authors.push_back({ false, value });
		else if (key == "--out") options.html_path = value;
		else if (key == "--json") options.json_path = value;
		else if (key == "--cache") options.cache_path = value;
		else if (key == "--exclude-repo") options.excluded.emplace(value);
		else refuse("unknown option: " + key);
	}
	if (options.months.empty()) refuse("--months is required");
	if (options.authors.empty()) refuse("--author or --author-email is required");
	return options;
}

void say(const std::string& line) {
	std::fprintf(stderr, "[code-volume] %s\n", line.c_str());
}

void write_file(const std::string& path, const std::string& content) {
	lapilli::fs::write_file(shared::path_from_utf8(path), content);
}

Json with_overflow(Json report, const std::vector<std::string>& days) {
	report.set("overflowDays", Json(Json::Array(days.begin(), days.end())));
	return report;
}

//画面に出るリポだけ、公開かどうかを調べる
std::set<std::string> find_private_repos(const GithubCommits& github, const Json& report) {
	std::set<std::string> asked;
	std::set<std::string> hidden;
	for (const Json& month : report.at("months").items()) {
		for (const Json& repo : month.at("topRepos").items()) {
			const std::string& name = repo.at("repo").as_string();
			if (asked.insert(name).second && github.is_private(name)) hidden.insert(name);
		}
	}
	return hidden;
}

void print_totals(const Json& report) {
	const auto field = [](const Json& owner, const char* key) { return owner.at(key).dump(); };
	std::string text;
	for (const Json& month : report.at("months").items()) {
		text += month.at("month").as_string() + "\tcode=" + field(month, "codeChanged") + "\tcodeWeekly=" + field(month, "weeklyAvgCodeChanged") + "\tall=" + field(month, "changed")
			+ "\tallWeekly=" + field(month, "weeklyAvgChanged") + "\tcommits=" + field(month, "commits") + "\n";
	}
	text += "average\tcodeMonthly=" + field(report, "monthlyAvgCodeChanged") + "\tcodeWeekly=" + field(report, "weeklyAvgCodeChanged") + "\tallMonthly=" + field(report, "monthlyAvgChanged")
		+ "\tallWeekly=" + field(report, "weeklyAvgChanged") + "\n";
	std::fputs(text.c_str(), stdout);
}

}

int run_command(const std::vector<std::string>& args, const EnvLookup& env) {
	const Options options = read_options(args);
	const std::string token = github::find_cli_token(env, nullptr);
	if (token.empty()) say("token が無いため未認証で呼びます (rate limit が厳しく、 private リポは取れません)");
	const GithubCommits github({ .base = github::api_base(env), .token = token, .user_agent = "memoria-code-volume", .stop = nullptr },
		[](std::chrono::milliseconds time) { std::this_thread::sleep_for(time); });
	CommitCache cache(shared::path_from_utf8(options.cache_path));
	const Collected collected = collect_commits(github, cache, {
		.months = options.months, .authors = options.authors,
		.is_excluded = [&](const std::string& repo) { return options.excluded && options.excluded->test(repo); },
		.report = say,
	});
	const Json report = make_report(options.months, collected.commits, options.authors, portus::iso_time(portus::now_ms()));
	if (options.json_path) write_file(*options.json_path, js::pretty_json(with_overflow(report, collected.overflow_days)) + "\n");
	if (options.html_path) write_file(*options.html_path, render_html(report, { collected.overflow_days, find_private_repos(github, report) }));
	const std::size_t searched = collected.commits.size();
	say("commits=" + std::to_string(searched) + " fetched=" + std::to_string(collected.fetched) + " cached=" + std::to_string(searched - collected.fetched)
		+ " overflow=" + std::to_string(collected.overflow_days.size()));
	print_totals(report);
	return 0;
}

}
