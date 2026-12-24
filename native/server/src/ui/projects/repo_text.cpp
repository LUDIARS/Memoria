#include "ui/projects/repo_text.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

#include <portus/util.hpp>

#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"

namespace memoria::server::ui::project_screen {

using portus::Json;

namespace {

constexpr std::int64_t kMinuteMs = 60'000;
constexpr std::int64_t kHourMs = 60 * kMinuteMs;
constexpr std::int64_t kDayMs = 24 * kHourMs;
constexpr std::int64_t kMonthMs = 30 * kDayMs;
constexpr std::int64_t kYearMs = 12 * kMonthMs;

struct CiLabel {
	std::string_view conclusion;
	std::string_view style;
	std::string_view text;
};
constexpr std::array kConclusions = std::to_array<CiLabel>({
	{ "success", "good", "✓ 成功" }, { "failure", "bad", "✗ 失敗" }, { "timed_out", "bad", "✗ 時間切れ" }, { "action_required", "bad", "! 操作待ち" },
	{ "cancelled", "plain", "取りやめ" }, { "skipped", "plain", "飛ばした" }, { "neutral", "plain", "—" },
});

CiLabel ci_label(const Json& repo) {
	if (portus::to_lower(repo.at("ci_status").as_string()) != "completed") return { "", "busy", "実行中" };
	const auto found = std::ranges::find(kConclusions, portus::to_lower(repo.at("ci_conclusion").as_string()), &CiLabel::conclusion);
	return found == kConclusions.end() ? CiLabel{ "", "plain", "不明" } : *found;
}

}

std::string ago(const Json& time, std::int64_t now_ms) {
	const std::string& text = time.as_string();
	if (text.empty()) return std::string(kNothing);
	const std::optional<std::int64_t> at = text.contains('T') ? js::parse_date(text) : js::parse_utc(text);
	if (!at) return text;
	const std::int64_t passed = now_ms - *at;
	if (passed < 0) return date_time(time);
	if (passed < kMinuteMs) return "たった今";
	if (passed < kHourMs) return std::to_string(passed / kMinuteMs) + "分前";
	if (passed < kDayMs) return std::to_string(passed / kHourMs) + "時間前";
	if (passed < kMonthMs) return std::to_string(passed / kDayMs) + "日前";
	if (passed < kYearMs) return std::to_string(passed / kMonthMs) + "ヶ月前";
	return std::to_string(passed / kYearMs) + "年前";
}

Html ci_badge(const Json& repo, std::int64_t now_ms) {
	if (repo.at("ci_status").as_string().empty()) return {};
	const CiLabel label = ci_label(repo);
	const std::string& name = repo.at("ci_workflow_name").as_string();
	const std::string& url = repo.at("ci_url").as_string();
	const std::optional<Link> link = web_link(url.empty() ? repo.at("html_url").as_string() + "/actions" : url);
	const std::string title = (name.empty() ? "CI" : name) + " (" + ago(repo.at("ci_run_at"), now_ms) + ")";
	if (!link) return html(R"(<span class="badge {}" title="{}">{}</span>)", label.style, title, label.text);
	return html(R"(<a class="badge {}" href="{}" target="_blank" rel="noopener noreferrer" title="{}">{}</a>)", label.style, *link, title, label.text);
}

}
