// Domain: daily-briefing
//Memoria の中にある材料の節: 取り込んだ記事とタスク
#include <algorithm>
#include <cstddef>
#include <exception>

#include "briefing/sections.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::briefing {

using portus::Json;

namespace {

constexpr std::size_t kShownTasks = 5;
constexpr std::size_t kShownTitleUnits = 50;

std::string failure_line(const std::exception& error) {
	return std::string("⚠️ 取得失敗（") + error.what() + "）";
}

std::vector<std::string> task_lines(const std::vector<Json>& tasks) {
	if (tasks.empty()) return { "✅ 未完了のタスクはありません" };
	const auto count_of = [&](const char* status) {
		return std::to_string(std::ranges::count_if(tasks, [&](const Json& task) { return task.at("status").as_string() == status; }));
	};
	std::vector<std::string> lines = { "todo " + count_of("todo") + " 件 / 進行中 " + count_of("doing") + " 件" };
	for (std::size_t at = 0; at < std::min(kShownTasks, tasks.size()); ++at) lines.push_back("・" + js::slice_units(tasks[at].at("title").as_string(), kShownTitleUnits));
	if (tasks.size() > kShownTasks) lines.push_back("…他 " + std::to_string(tasks.size() - kShownTasks) + " 件");
	return lines;
}

}

Section news_section(double minutes, const std::function<Json()>& articles) {
	Section section{ "news", "📰 直近" + js::to_string(minutes) + "分のニュース", {} };
	try {
		const Json found = articles();
		for (const Json& article : found.items()) {
			const std::string& feed = article.at("feed_title").as_string();
			section.lines.push_back("・" + js::to_string(article.at("title")) + (feed.empty() ? "" : "（" + feed + "）"));
		}
		if (section.lines.empty()) section.lines.emplace_back("（この時間帯の新着はありません）");
	} catch (const std::exception& error) {
		section.lines = { failure_line(error) };
		section.is_failed = true;
	}
	return section;
}

Section task_section(const std::function<std::vector<Json>()>& tasks) {
	Section section{ "tasks", "📋 今日のタスク", {} };
	try {
		section.lines = task_lines(tasks());
	} catch (const std::exception& error) {
		section.lines = { failure_line(error) };
		section.is_failed = true;
	}
	return section;
}

}
