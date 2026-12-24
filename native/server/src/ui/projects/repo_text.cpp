// Domain: web-frontend
#include "ui/projects/repo_text.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

#include <portus/util.hpp>

#include "ui/links.hpp"

namespace memoria::server::ui::project_screen {

using portus::Json;

namespace {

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
