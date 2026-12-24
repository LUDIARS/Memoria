// Domain: code-volume
//集計と出力は native/parity/code-volume.mjs で Node 版と比べる。ここは、月の境目と、数の見せ方
#include "code_volume/report.hpp"

#include <string>

#include "code_volume/command.hpp"
#include "code_volume/period.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

Json commit(const char* sha, const char* repo, const char* authored_at, double lines) {
	return Json::object({
		{ "sha", sha }, { "repo", repo }, { "authoredAt", authored_at }, { "additions", lines }, { "deletions", 0 },
		{ "files", Json::array({ Json::object({ { "path", "a.ts" }, { "additions", lines }, { "deletions", 0 } }) }) }, { "filesTruncated", false },
	});
}

}

TEST(code_volume_months, "コード量: 月の長さと、日本時間での月") {
	CHECK_EQ(code_volume::days_in_month("2024-02"), 29);
	CHECK_EQ(code_volume::days_in_month(" 2026-09 "), 30);
	CHECK_STR(code_volume::month_of("2026-08-31T15:00:00Z"), "2026-09");
	CHECK_STR(code_volume::month_of("2026-08-31T14:59:59Z"), "2026-08");
	CHECK_THROWS(code_volume::month_of("いつか"));
	for (const char* const month : { "2026-13", "2026-00", "2026-1", "", "2026/01" }) CHECK_THROWS(code_volume::check_month(month));
}

TEST(code_volume_ranges, "コード量: 検索の範囲は、前後 1 日を足した月を隙間なく覆う") {
	const std::vector<code_volume::DateRange> ranges = code_volume::search_ranges("2026-12");
	CHECK_EQ(ranges.size(), 5u);
	CHECK_STR(ranges.front().from, "2026-11-30");
	CHECK_STR(ranges.front().to, "2026-12-06");
	CHECK_STR(ranges[1].from, "2026-12-07");
	CHECK_STR(ranges.back().to, "2027-01-01");
	const std::vector<code_volume::DateRange> days = code_volume::split_by_day({ "2026-02-28", "2026-03-01" });
	CHECK_EQ(days.size(), 2u);
	CHECK_STR(days.back().from, "2026-03-01");
	CHECK_STR(days.back().to, "2026-03-01");
}

TEST(code_volume_report, "コード量: 同じコミットは 1 度だけ数え、非公開のリポの名前は出さない") {
	const Json report = code_volume::make_report({ "2026-01" }, { commit("1", "o/<a>", "2026-01-02T00:00:00Z", 1234567), commit("1", "o/<a>", "2026-01-02T00:00:00Z", 1), commit("2", "o/secret", "2026-01-03T00:00:00Z", 5) }, { { true, "me" } }, "x");
	CHECK_EQ(report.at("months").items().front().at("commits").as_number(), 2);
	CHECK_EQ(report.at("monthlyAvgCodeChanged").as_number(), 1234572);
	const std::string html = code_volume::render_html(report, { .overflow_days = {}, .private_repos = { "o/secret" } });
	CHECK(html.find("o/&lt;a&gt; <span class=\"muted\">1,234,567</span>、非公開リポ (1 件)") != std::string::npos);
	CHECK(html.find("o/secret") == std::string::npos);
}

TEST(code_volume_options, "コード量: 引数が足りなければ、何も聞かずに断る") {
	const EnvLookup nothing = [](const char*) { return std::nullopt; };
	CHECK_THROWS(code_volume::run_command({}, nothing));
	CHECK_THROWS(code_volume::run_command({ "--months", "2026-01" }, nothing));
	CHECK_THROWS(code_volume::run_command({ "--months", "2026-01", "--author", "me", "--exclude-repo", "(" }, nothing));
}
