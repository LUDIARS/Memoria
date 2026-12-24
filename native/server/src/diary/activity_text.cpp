// Domain: memo-and-diary
#include "diary/activity_text.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <vector>

#include <portus/text.hpp>

#include "diary/stored_time.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kMaxTimelineLines = 800;
constexpr std::size_t kTimelineUnits = 160;
constexpr std::size_t kMaxListed = 30;
constexpr std::size_t kListedUnits = 140;
constexpr std::size_t kMaxInSection = 10;
constexpr std::size_t kSectionUnits = 120;

std::string tag_of(const std::string& kind) {
	if (kind == "git_commit") return "git";
	return kind == "claude_code_prompt" ? "cc" : kind;
}

//`${head} [${tag}]${source} ${content}`.trim()
std::string event_line(const std::string& head, const Json& event, std::size_t max_units) {
	const std::string& source = event.at("source").as_string();
	const std::string line = head + " [" + tag_of(event.at("kind").as_string()) + "]" + (source.empty() ? "" : " " + source + ":") + " "
		+ js::slice_units(js::single_spaced(event.at("content").as_string()), max_units);
	return std::string(portus::ecma_trim(line));
}

//同じ時刻のものは、もとの並び (新しい順) のまま
std::vector<Json> oldest_first(const Json& activity) {
	std::vector<Json> events = activity.at("items").items();
	std::ranges::stable_sort(events, {}, [](const Json& event) { return parse_stored_time(event.at("occurred_at").as_string()).value_or(0); });
	return events;
}

std::string more_line(std::size_t total, std::size_t shown) {
	return total > shown ? "\n- … ほか " + std::to_string(total - shown) + " 件" : "";
}

}

std::optional<std::string> activity_counts(const Json& activity) {
	const double total = activity.at("total").as_number();
	if (total == 0) return std::nullopt;
	std::string out;
	const auto add = [&](const char* kind, const char* label) {
		const Json& count = activity.at("kinds").at(kind);
		if (count.as_number() == 0) return;
		out += (out.empty() ? "" : " / ") + std::string(label) + " " + js::to_string(count) + " 件";
	};
	add("git_commit", "git commit");
	add("claude_code_prompt", "Claude Code 指示");
	return out.empty() ? js::to_string(total) + " 件" : out;
}

std::string activity_timeline(const Json& activity) {
	const std::vector<Json> events = oldest_first(activity);
	std::string out;
	for (std::size_t at = events.size() - std::min(events.size(), kMaxTimelineLines); at < events.size(); ++at) {
		if (!out.empty()) out += "\n";
		out += event_line(local_clock(events[at].at("occurred_at").as_string()).value_or("NaN:NaN"), events[at], kTimelineUnits);
	}
	return out;
}

std::string activity_text(const Json& activity) {
	const std::optional<std::string> counts = activity_counts(activity);
	if (!counts) return "(なし)";
	const std::vector<Json> events = oldest_first(activity);
	std::string out = "- 合計: " + *counts;
	for (std::size_t at = 0; at < std::min(events.size(), kMaxListed); ++at) {
		out += "\n" + event_line("- " + shown_clock(events[at].at("occurred_at").as_string()), events[at], kListedUnits);
	}
	return out + more_line(events.size(), kMaxListed);
}

std::string activity_section(const Json& activity) {
	const std::optional<std::string> counts = activity_counts(activity);
	if (!counts) return "";
	const Json::Array& events = activity.at("items").items();
	std::string out = "## 開発活動\n合計: " + *counts;
	for (std::size_t at = 0; at < std::min(events.size(), kMaxInSection); ++at) {
		out += "\n" + event_line("- " + written_clock(events[at].at("occurred_at").as_string()), events[at], kSectionUnits);
	}
	return out + more_line(events.size(), kMaxInSection);
}

}
