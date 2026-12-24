// Domain: web-frontend
#include "ui/queue/screens.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr std::size_t kShownHistory = 30;
constexpr std::string_view kBusyRefresh = "2";
constexpr std::string_view kIdleRefresh = "5";

struct Group {
	std::string_view key;
	std::string_view label;
};
constexpr std::array kGroups = std::to_array<Group>({
	{ "summary", "📑 ブックマーク要約" }, { "dig", "🔎 ディグ" }, { "wordcloud", "🌐 ワードクラウド" }, { "diary", "📅 日記" }, { "weekly", "📆 週報" }, { "domain", "🏷 ドメイン分類" },
	{ "page", "📄 ページ情報" }, { "meal", "🍽 食事解析" }, { "ai_analysis", "🤖 AI 分析 (接続先 / プロセスなど)" },
});

struct Job {
	std::string_view group;
	Json item;

	[[nodiscard]] double time(const char* name) const { return item.at(name).as_number(); }		//無ければ 0
};

std::vector<Job> jobs_of(const Json& queues, const char* list) {
	std::vector<Job> jobs;
	for (const Group& group : kGroups) {
		for (const Json& item : queues.at(group.key).at(list).items()) jobs.push_back({ group.label, item });
	}
	return jobs;
}

//題。無ければ、何についての仕事か
std::string job_name(const Json& item) {
	const std::string kind = plain(item.at("kind"));
	const std::string head = kind.empty() ? "" : "[" + kind + "] ";
	if (js::truthy(item.at("title"))) return head + plain(item.at("title"));
	for (const auto& [name, label] : { std::pair("bookmarkId", "ブックマーク"), std::pair("sessionId", "ディグ"), std::pair("cloudId", "雲"), std::pair("meal_id", "食事") }) {
		if (!item.at(name).is_null()) return head + label + " #" + plain(item.at(name));
	}
	for (const char* name : { "date", "weekStart", "domain", "url" }) {
		if (js::truthy(item.at(name))) return head + plain(item.at(name));
	}
	return head + "#" + plain(item.at("seq"));
}

Html running_view(const std::vector<Job>& waiting) {
	Html items;
	for (const Job& job : waiting) {
		if (job.item.at("status") != Json("running")) continue;
		const double started = job.time("startedAt");
		items += html(R"(<li><div class="muted">{}</div><b class="pulse">{}</b><div class="muted">経過 {} · #{}</div></li>)",
			job.group, job_name(job.item), elapsed(started > 0 ? static_cast<double>(portus::now_ms()) - started : 0), plain(job.item.at("seq")));
	}
	return items.empty() ? empty_note("いま動いている作業はありません") : html(R"(<ul class="rows">{}</ul>)", items);
}

Html waiting_view(const std::vector<Job>& waiting) {
	Html counts;
	std::size_t total = 0;
	for (const Group& group : kGroups) {
		const auto count = static_cast<std::size_t>(std::ranges::count_if(waiting, [&](const Job& job) { return job.group == group.label && job.item.at("status") == Json("queued"); }));
		if (count > 0) counts += badge(std::string(group.label) + " " + std::to_string(count), "busy");
		total += count;
	}
	return total == 0 ? Html() : html(R"(<p class="labels">待機中 ({}): {}</p>)", total, counts);
}

Html history_view(std::vector<Job> done) {
	std::ranges::stable_sort(done, std::greater<>(), [](const Job& job) { return job.time("finishedAt"); });
	if (done.size() > kShownHistory) done.erase(done.begin() + static_cast<std::ptrdiff_t>(kShownHistory), done.end());
	Html items;
	for (const Job& job : done) {
		const bool is_good = job.item.at("status") == Json("done");
		const std::string& error = job.item.at("error").as_string();
		const bool has_times = job.time("startedAt") > 0 && job.time("finishedAt") > 0;
		items += html(R"(<li>{}<div class="job"><div class="muted">{}</div>{}{}</div><span class="muted">{} · {}</span></li>)", is_good ? badge("✓ 済み", "good") : badge("✗ 失敗", "bad"), job.group, job_name(job.item),
			error.empty() ? Html() : html(R"(<div class="failure">{}</div>)", error), date_time_of(job.time("finishedAt")), has_times ? elapsed(job.time("finishedAt") - job.time("startedAt")) : std::string(kNothing));
	}
	return items.empty() ? empty_note("履歴はまだありません") : html(R"(<ul class="rows jobs">{}</ul>)", items);
}

Reply show(Visit& visit) {
	const Json queues = visit.get("/api/queue/items");
	const std::vector<Job> waiting = jobs_of(queues, "items");
	return visit.show({
		.tab = "queue",
		.body = html(R"(<p class="muted">ブックマーク要約・ディグ・ワードクラウド・日記・週報・ドメイン分類・ページ情報などの、裏で進む作業です。</p><div id="queue" data-refresh="{}">{}{}<h3>履歴</h3>{}</div>)",
			waiting.empty() ? kIdleRefresh : kBusyRefresh, running_view(waiting), waiting_view(waiting), history_view(jobs_of(queues, "history"))),
		.styles = { "queue.css" },
	});
}

}

void add_queue_screens(Screens& screens) {
	screens.show("/ui/queue", show);
}

}
