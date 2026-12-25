// Domain: web-frontend
#include "ui/dev_throughput/throughput_view.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string_view>
#include <utility>
#include <vector>

#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::throughput_screen {

using portus::Json;

namespace {

constexpr std::size_t kTopRepos = 3;
constexpr std::string_view kOwner = "LUDIARS/";

//1 つの列の、全部の日を通した数。null はまだ集計していない日
struct Column {
	std::string_view key;
	double total = 0;
	double highest = 0;
	int days = 0;
};

Column column_of(const Json& days, std::string_view key) {
	Column column{ .key = key };
	for (const Json& day : days.items()) {
		const Json& value = day.at(key);
		if (!value.is_number()) continue;
		column.total += value.as_number();
		column.highest = std::max(column.highest, value.as_number());
		column.days += 1;
	}
	return column;
}

std::string per_day(const Column& column) {
	return column.days > 0 ? fixed(column.total / column.days, 1) : std::string(kNothing);
}

Html cell(const Json& day, const Column& column) {
	const Json& value = day.at(column.key);
	if (!value.is_number()) return html(R"(<td class="muted">{}</td>)", kNothing);
	return html(R"(<td><progress max="{}" value="{}"></progress><span>{}</span></td>)", plain(std::max(1.0, column.highest)), plain(value), grouped(value.as_number()));
}

std::string busiest_repos(const Json& by_repo) {
	std::vector<std::pair<std::string, double>> repos;
	for (const auto& [name, count] : by_repo.members()) repos.emplace_back(name.starts_with(kOwner) ? name.substr(kOwner.size()) : name, count.as_number());
	std::ranges::stable_sort(repos, std::ranges::greater{}, &std::pair<std::string, double>::second);
	std::string out;
	for (std::size_t at = 0; at < std::min(kTopRepos, repos.size()); ++at) out += (at > 0 ? " · " : "") + repos[at].first + " " + grouped(repos[at].second);
	return out;
}

Html collecting_state(const Json& sync, bool is_waiting) {
	if (is_waiting) return html(R"(<span class="pulse">集計しています…</span>)");
	const Json& error = sync.at("lastError");
	const Json& finished = sync.at("lastFinishedAt");
	return html(R"(<span class="muted">最後の集計 {}</span>{})", finished.is_null() ? std::string("まだ") : date_time(finished), error.is_null() ? Html() : html(R"( <span class="failure">⚠ {}</span>)", plain(error)));
}

}

Html throughput_view(const Visit& visit, const Json& collected, const std::string& started_after) {
	constexpr std::string_view kRefreshSeconds = "3";
	const Json& days = collected.at("days");
	const Json& sync = collected.at("sync");
	const bool is_waiting = sync.at("running").as_bool() || (!started_after.empty() && plain(sync.at("lastFinishedAt")) == (started_after == "none" ? "" : started_after));
	const Following collecting = follow(visit, is_waiting, "dev-throughput", "now", kRefreshSeconds);
	const Column merges = column_of(days, "rvMerged");
	const Column commits = column_of(days, "commits");
	const Column lines = column_of(days, "codeAdditions");
	Html rows;
	for (const Json& day : days.items()) {
		rows += html(R"(<tr><th scope="row">{}</th>{}{}{}<td class="muted">{}</td></tr>)", calendar_day(day.at("day").as_string()), cell(day, merges), cell(day, commits), cell(day, lines), busiest_repos(day.at("rvByRepo")));
	}
	return html(R"(<section id="throughput" class="panel" data-refresh="{}" data-chain="{}"><div class="toolbar"><h2>📊 直近 {} 日の開発量</h2><span class="grow"></span>{}{}</div>
<p>Revisor でのマージ <b>{}</b> 件 (1 日 {}) · コミット <b>{}</b> 件 (1 日 {}) · 足したコード <b>{}</b> 行 (集計済みの {} 日で 1 日 {} 行)</p>
<div class="wide-table"><table class="numbers throughput"><thead><tr><th>日付</th><th>マージ</th><th>コミット</th><th>足した行数</th><th>マージの多いリポ</th></tr></thead><tbody>{}</tbody></table></div>
<p class="muted">マージは、Revisor でマージされた PR の数です (最後に更新された日で数えます)。コミットは、GitHub の LUDIARS の既定のブランチに載ったものの数です。足した行数は、マージではないコミットで足されたソースの行数で、生成物を除き、消した行は引きません。「{}」はまだ集計していない日です。日付は日本時間です。</p></section>)",
		collecting.seconds, collecting.chains, days.items().size(), collecting_state(sync, is_waiting), action_button({ .action = std::string(kPath) + "/collect", .label = "今すぐ集計", .part = "throughput" }),
		grouped(merges.total), per_day(merges), grouped(commits.total), per_day(commits), lines.days > 0 ? grouped(lines.total) : std::string(kNothing), lines.days, per_day(lines), rows, kNothing);
}

}
